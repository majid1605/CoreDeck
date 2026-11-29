#pragma once
#include "application/instance_registry.h"
#include "infrastructure/instance_repository.h"
#include <QMainWindow>
#include <memory>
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
    std::unique_ptr<InstanceRepository> repository_;
    QTableWidget* table_{nullptr};
};
} // namespace coredeck
