#pragma once
#include "application/instance_registry.h"
#include <QMainWindow>
class QTableWidget;

namespace coredeck {
class MainWindow final : public QMainWindow {
public:
    explicit MainWindow(QWidget* parent = nullptr);
private:
    void refreshInstances();
    void addInstance();
    void removeSelectedInstance();
    InstanceRegistry registry_;
    QTableWidget* table_{nullptr};
};
} // namespace coredeck
