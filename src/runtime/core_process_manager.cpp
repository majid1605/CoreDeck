#include "runtime/core_process_manager.h"
namespace coredeck {
CoreProcessManager::CoreProcessManager(QObject* parent):QObject(parent){}
CoreProcessManager::~CoreProcessManager(){stopAll(0);}
CoreProcess* CoreProcessManager::start(const QUuid& id,const QString& program,const QStringList& args,const QString& workingDirectory){
    if(id.isNull())return nullptr;
    auto* existing=processes_.value(id,nullptr);
    if(existing&&(existing->state()==InstanceState::Starting||existing->state()==InstanceState::Running||existing->state()==InstanceState::Stopping))return nullptr;
    if(existing){processes_.remove(id);existing->deleteLater();}
    auto* process=new CoreProcess(id,this);
    if(!process->start(program,args,workingDirectory)){process->deleteLater();return nullptr;}
    processes_.insert(id,process);
    connect(process,&CoreProcess::finished,this,[this,id,process](int,QProcess::ExitStatus){
        if(processes_.value(id)==process){/* Keep the stopped process available for diagnostics until the next start. */}
    });
    return process;
}
bool CoreProcessManager::stop(const QUuid& id,int timeout){
    auto* process=processes_.value(id,nullptr);if(!process)return false;
    if(!process->isRunning())return false;
    process->stop(timeout);return true;
}
void CoreProcessManager::stopAll(int timeout){for(auto* process:processes_)if(process)process->stop(timeout);}
CoreProcess* CoreProcessManager::find(const QUuid& id)const{return processes_.value(id,nullptr);}
bool CoreProcessManager::remove(const QUuid& id){
    auto* process=processes_.value(id,nullptr);
    if(!process)return true;
    if(process->isRunning()||process->state()==InstanceState::Starting||
       process->state()==InstanceState::Running||process->state()==InstanceState::Stopping)
        return false;
    processes_.remove(id);
    process->deleteLater();
    return true;
}
qsizetype CoreProcessManager::count()const noexcept{return processes_.size();}
} // namespace coredeck
