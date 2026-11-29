#include "ui/main_window.h"
#include "application/port_allocator.h"
#include <QAction>
#include <QDir>
#include <QHeaderView>
#include <QInputDialog>
#include <QLineEdit>
#include <QMessageBox>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTableWidget>
#include <QToolBar>

namespace coredeck {
MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowTitle(QStringLiteral("CoreDeck"));
    resize(960, 600);
    const QString dataDirectory = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (!QDir().mkpath(dataDirectory)) {
        QMessageBox::critical(this, QStringLiteral("CoreDeck storage error"),
            QStringLiteral("Could not create the application data directory."));
    } else {
        repository_ = std::make_unique<InstanceRepository>(dataDirectory + QStringLiteral("/coredeck.sqlite"));
        if (!repository_->isOpen()) {
            QMessageBox::critical(this, QStringLiteral("CoreDeck database error"), repository_->lastError());
        } else if (!repository_->resetTransientStates()) {
            QMessageBox::critical(this, QStringLiteral("CoreDeck database error"), repository_->lastError());
        } else {
            const auto savedInstances = repository_->all();
            for (const auto& item : savedInstances) {
                QString error;
                if (!registry_.add(item, &error))
                    QMessageBox::warning(this, QStringLiteral("Invalid saved Instance"),
                        item.name + QStringLiteral(": ") + error);
            }
            if (savedInstances.isEmpty()) {
                Instance initial; initial.name = QStringLiteral("Default");
                QString error;
                if (!registry_.add(initial, &error) || !repository_->save(initial)) {
                    registry_.remove(initial.id);
                    QMessageBox::warning(this, QStringLiteral("Default Instance"),
                        error.isEmpty() ? repository_->lastError() : error);
                }
            }
        }
    }
    auto* toolbar = addToolBar(QStringLiteral("Instances"));
    toolbar->setMovable(false);
    QAction* addAction = toolbar->addAction(QStringLiteral("Add Instance"));
    QAction* removeAction = toolbar->addAction(QStringLiteral("Remove Instance"));
    connect(addAction, &QAction::triggered, this, [this] { addInstance(); });
    connect(removeAction, &QAction::triggered, this, [this] { removeSelectedInstance(); });
    table_ = new QTableWidget(this);
    table_->setColumnCount(5);
    table_->setHorizontalHeaderLabels({QStringLiteral("Name"), QStringLiteral("Core"),
        QStringLiteral("SOCKS Port"), QStringLiteral("HTTP Port"), QStringLiteral("State")});
    table_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    setCentralWidget(table_);
    statusBar()->showMessage(QStringLiteral("Instances are stored locally. Proxy runtime is not implemented yet."));
    refreshInstances();
    if (repository_) {
        const QUuid lastActive(repository_->setting(QStringLiteral("last_active_instance")));
        for (int row = 0; row < table_->rowCount(); ++row) {
            if (QUuid(table_->item(row, 0)->data(Qt::UserRole).toString()) == lastActive) {
                table_->setCurrentCell(row, 0); break;
            }
        }
    }
    connect(table_, &QTableWidget::currentCellChanged, this,
        [this](int currentRow, int, int, int) {
            if (!repository_ || currentRow < 0 || !table_->item(currentRow, 0)) return;
            repository_->setSetting(QStringLiteral("last_active_instance"),
                table_->item(currentRow, 0)->data(Qt::UserRole).toString());
        });
}
void MainWindow::refreshInstances() {
    const auto instances = registry_.all();
    table_->setRowCount(static_cast<int>(instances.size()));
    for (qsizetype row = 0; row < instances.size(); ++row) {
        const auto& item = instances.at(row);
        const int r = static_cast<int>(row);
        table_->setItem(r, 0, new QTableWidgetItem(item.name));
        table_->setItem(r, 1, new QTableWidgetItem(coreTypeName(item.coreType)));
        table_->setItem(r, 2, new QTableWidgetItem(QString::number(item.socksPort)));
        table_->setItem(r, 3, new QTableWidgetItem(QString::number(item.httpPort)));
        table_->setItem(r, 4, new QTableWidgetItem(instanceStateName(item.state)));
        table_->item(r, 0)->setData(Qt::UserRole, item.id.toString(QUuid::WithoutBraces));
    }
}
void MainWindow::addInstance() {
    if (!repository_ || !repository_->isOpen()) {
        QMessageBox::warning(this, QStringLiteral("Storage unavailable"),
            QStringLiteral("The database is unavailable; Instances cannot be saved.")); return;
    }
    bool accepted = false;
    const QString name = QInputDialog::getText(this, QStringLiteral("New Instance"),
        QStringLiteral("Instance name:"), QLineEdit::Normal, QString(), &accepted);
    if (!accepted) return;
    PortAllocator allocator;
    const auto ports = allocator.findAvailable(registry_.all());
    if (!ports) {
        QMessageBox::critical(this, QStringLiteral("No free ports"),
            QStringLiteral("No available adjacent SOCKS/HTTP port pair was found.")); return;
    }
    Instance item; item.name = name;
    item.socksPort = ports->socks; item.httpPort = ports->http;
    QString error;
    if (!registry_.add(item, &error)) {
        QMessageBox::warning(this, QStringLiteral("Cannot add Instance"), error); return;
    }
    if (!repository_->save(item)) {
        registry_.remove(item.id);
        QMessageBox::critical(this, QStringLiteral("Cannot save Instance"), repository_->lastError()); return;
    }
    refreshInstances();
}
void MainWindow::removeSelectedInstance() {
    const int row = table_->currentRow();
    if (row < 0) return;
    const QUuid id(table_->item(row, 0)->data(Qt::UserRole).toString());
    const Instance* selected = registry_.find(id);
    if (!selected) return;
    if (selected->state != InstanceState::Stopped && selected->state != InstanceState::Failed) {
        QMessageBox::warning(this, QStringLiteral("Instance is active"),
            QStringLiteral("Stop the Instance before removing it.")); return;
    }
    if (!repository_ || !repository_->remove(id)) {
        QMessageBox::critical(this, QStringLiteral("Cannot update database"),
            repository_ ? repository_->lastError() : QStringLiteral("Database is unavailable.")); return;
    }
    QString error;
    if (!registry_.remove(id, &error)) {
        QMessageBox::warning(this, QStringLiteral("Cannot remove Instance"), error); return;
    }
    if (repository_) {
        const auto remaining = registry_.all();
        repository_->setSetting(QStringLiteral("last_active_instance"),
            remaining.isEmpty() ? QString() : remaining.first().id.toString());
    }
    refreshInstances();
}
} // namespace coredeck
