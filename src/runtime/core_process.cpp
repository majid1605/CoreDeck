#include "runtime/core_process.h"
#include <QDir>
#include <QFileInfo>
#include <QProcessEnvironment>
#include <QTimer>
namespace coredeck {
CoreProcess::CoreProcess(QUuid instanceId,QObject* parent):QObject(parent),instanceId_(std::move(instanceId)){
    process_.setProcessChannelMode(QProcess::SeparateChannels);
    connect(&process_,&QProcess::started,this,[this]{setState(InstanceState::Running);});
    connect(&process_,&QProcess::readyReadStandardOutput,this,[this]{readOutput();});
    connect(&process_,&QProcess::readyReadStandardError,this,[this]{readOutput();});
    connect(&process_,&QProcess::errorOccurred,this,[this](QProcess::ProcessError error){
        if(error==QProcess::Crashed&&stopRequested_)return;
        const QString message=process_.errorString();emit processError(message);
        if(error==QProcess::FailedToStart){
            setState(InstanceState::Failed);
            // QProcess does not emit finished() when the executable cannot start.
            // Emit the same lifecycle completion signal so crash recovery and
            // observers see one consistent terminal event.
            // Defer completion to the next event-loop turn. FailedToStart can
            // be reported synchronously on Windows, while callers attach their
            // lifecycle observers immediately after start() returns.
            QTimer::singleShot(0, this, [this] {
                emit finished(-1, QProcess::CrashExit);
            });
        }
    });
    connect(&process_,qOverload<int,QProcess::ExitStatus>(&QProcess::finished),this,
        [this](int code,QProcess::ExitStatus status){
            readOutput();
            const bool expectedStop=stopRequested_;
            stopRequested_=false;
            setState(expectedStop||(status==QProcess::NormalExit&&code==0)?InstanceState::Stopped:InstanceState::Failed);
            emit finished(code,status);
        });
}
CoreProcess::~CoreProcess(){if(process_.state()!=QProcess::NotRunning){process_.kill();process_.waitForFinished(1000);}}
QUuid CoreProcess::instanceId()const noexcept{return instanceId_;}
InstanceState CoreProcess::state()const noexcept{return state_;}
bool CoreProcess::isRunning()const noexcept{return process_.state()!=QProcess::NotRunning;}
qint64 CoreProcess::processId() const noexcept { return process_.processId(); }
void CoreProcess::setState(InstanceState value){if(state_==value)return;state_=value;emit stateChanged(value);}
bool CoreProcess::start(const QString& program,const QStringList& arguments,const QString& workingDirectory){
    if(program.trimmed().isEmpty()||process_.state()!=QProcess::NotRunning||(state_!=InstanceState::Stopped&&state_!=InstanceState::Failed))return false;
    stopRequested_=false;process_.setProgram(program);process_.setArguments(arguments);
    if(!workingDirectory.isEmpty())process_.setWorkingDirectory(workingDirectory);
    const QFileInfo executable(program);
    const QDir bundleDirectory = executable.absoluteDir();
    const QProcessEnvironment inherited = QProcessEnvironment::systemEnvironment();
    QProcessEnvironment environment = inherited;
#ifdef Q_OS_WIN
    // The Tor Expert Bundle keeps its DLLs beside tor.exe while PT clients live
    // in the transports subdirectory. Propagate both locations to child PTs.
    QStringList runtimePaths{bundleDirectory.absolutePath()};
    for (const QString& name : {QStringLiteral("pluggable_transports"), QStringLiteral("transports")}) {
        const QString transportDirectory = bundleDirectory.filePath(name);
        if (QFileInfo(transportDirectory).isDir()) runtimePaths.append(transportDirectory);
    }
    const QString existing = inherited.value(QStringLiteral("PATH"));
    if (!existing.isEmpty()) runtimePaths.append(existing.split(QDir::listSeparator(), Qt::SkipEmptyParts));
    environment.insert(QStringLiteral("PATH"), runtimePaths.join(QDir::listSeparator()));
#else
    // Tor Expert Bundles ship private shared libraries beside the executable.
    // Prefer those libraries over incompatible system copies (notably libevent),
    // while preserving the user's existing loader search path.
    QStringList libraryPaths;
    for (const QString& relative : {QStringLiteral("."), QStringLiteral("lib"),
                                    QStringLiteral("lib64"), QStringLiteral("lib/x86_64-linux-gnu"),
                                    QStringLiteral("lib/aarch64-linux-gnu"),
                                    QStringLiteral("pluggable_transports")}) {
        const QString candidate = bundleDirectory.absoluteFilePath(relative);
        if (QFileInfo(candidate).isDir() && !libraryPaths.contains(candidate))
            libraryPaths.append(candidate);
    }
    const QString existing = inherited.value(QStringLiteral("LD_LIBRARY_PATH"));
    if (!existing.isEmpty()) libraryPaths.append(existing.split(QLatin1Char(':'), Qt::SkipEmptyParts));
    if (!libraryPaths.isEmpty())
        environment.insert(QStringLiteral("LD_LIBRARY_PATH"), libraryPaths.join(QLatin1Char(':')));
#endif
    process_.setProcessEnvironment(environment);
    setState(InstanceState::Starting);process_.start();return true;
}
void CoreProcess::stop(int gracefulTimeoutMs){
    if(process_.state()==QProcess::NotRunning)return;
    stopRequested_=true;setState(InstanceState::Stopping);process_.terminate();
    QTimer::singleShot(qMax(0,gracefulTimeoutMs),this,[this]{if(process_.state()!=QProcess::NotRunning)process_.kill();});
}
void CoreProcess::readOutput(){
    const QByteArray out=process_.readAllStandardOutput();const QByteArray err=process_.readAllStandardError();
    if(!out.isEmpty())emit logMessage(QString::fromUtf8(out));if(!err.isEmpty())emit logMessage(QString::fromUtf8(err));
}
} // namespace coredeck
