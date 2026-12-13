#include "runtime/process_stats.h"
#include <QFile>
#include <QStringList>
#ifdef Q_OS_WIN
#  define NOMINMAX
#  include <windows.h>
#  include <psapi.h>
#else
#  include <unistd.h>
#endif
namespace coredeck {
#ifdef Q_OS_WIN
namespace {
quint64 fileTimeValue(const FILETIME& value) {
    ULARGE_INTEGER result{}; result.LowPart=value.dwLowDateTime; result.HighPart=value.dwHighDateTime; return result.QuadPart;
}
quint64 previousSystemTime=0, previousProcessTime=0;
bool firstCall=true;
}
#else
namespace {
quint64 previousTotalTime=0, previousProcessTime=0;
bool firstCall=true;
}
#endif
ProcessStats getProcessStats(qint64 pid) {
#ifdef Q_OS_WIN
    ProcessStats stats;
    if(pid<=0||static_cast<quint64>(pid)>MAXDWORD)return stats;
    HANDLE process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|PROCESS_VM_READ,FALSE,static_cast<DWORD>(pid));
    if(!process)return stats;
    FILETIME creationTime{},exitTime{},kernelTime{},userTime{},idleTime{},systemKernelTime{},systemUserTime{};
    PROCESS_MEMORY_COUNTERS_EX memory{};memory.cb=sizeof(memory);
    const bool processOk=GetProcessTimes(process,&creationTime,&exitTime,&kernelTime,&userTime)!=0;
    const bool systemOk=GetSystemTimes(&idleTime,&systemKernelTime,&systemUserTime)!=0;
    const bool memoryOk=GetProcessMemoryInfo(process,reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memory),sizeof(memory))!=0;
    CloseHandle(process);
    if(!processOk||!systemOk||!memoryOk)return stats;
    const quint64 processTime=fileTimeValue(kernelTime)+fileTimeValue(userTime);
    const quint64 systemTime=fileTimeValue(systemKernelTime)+fileTimeValue(systemUserTime);
    if(!firstCall&&systemTime>previousSystemTime&&processTime>=previousProcessTime){
        stats.cpuPercent=(static_cast<double>(processTime-previousProcessTime)/static_cast<double>(systemTime-previousSystemTime))*100.0;
    }
    firstCall=false;previousSystemTime=systemTime;previousProcessTime=processTime;
    stats.memoryBytes=static_cast<quint64>(memory.WorkingSetSize);stats.valid=true;return stats;
#else
    ProcessStats stats;
    if(pid<=0)return stats;
    QFile statFile(QStringLiteral("/proc/%1/stat").arg(pid));
    if(!statFile.open(QIODevice::ReadOnly|QIODevice::Text))return stats;
    const QByteArray line=statFile.readLine();
    const qsizetype commandEnd=line.lastIndexOf(')');
    if(commandEnd<0)return stats;
    const QStringList fields=QString::fromLatin1(line.mid(commandEnd+1)).trimmed().split(QLatin1Char(' '),Qt::SkipEmptyParts);
    if(fields.size()<22)return stats;
    // After comm, index 0 is state (field 3): utime/stime are 11/12
    // and rss is field 24 (index 21), measured in pages.
    bool userOk=false,systemOk=false,memoryOk=false;
    const quint64 userTicks=fields.at(11).toULongLong(&userOk);
    const quint64 systemTicks=fields.at(12).toULongLong(&systemOk);
    const qint64 residentPages=fields.at(21).toLongLong(&memoryOk);
    const long pageSize=sysconf(_SC_PAGESIZE);
    if(!userOk||!systemOk||!memoryOk||residentPages<0||pageSize<=0)return stats;
    QFile procStat(QStringLiteral("/proc/stat"));
    if(!procStat.open(QIODevice::ReadOnly|QIODevice::Text))return stats;
    const QList<QByteArray> cpuFields=procStat.readLine().simplified().split(' ');
    if(cpuFields.size()<8)return stats;
    quint64 totalTicks=0;
    for(qsizetype i=1;i<qMin<qsizetype>(9,cpuFields.size());++i){
        bool ok=false;const quint64 value=cpuFields.at(i).toULongLong(&ok);if(!ok)return stats;totalTicks+=value;
    }
    const quint64 processTicks=userTicks+systemTicks;
    if(!firstCall&&totalTicks>previousTotalTime&&processTicks>=previousProcessTime){
        stats.cpuPercent=(static_cast<double>(processTicks-previousProcessTime)/static_cast<double>(totalTicks-previousTotalTime))*100.0;
    }
    firstCall=false;previousTotalTime=totalTicks;previousProcessTime=processTicks;
    // Report resident RAM (RSS), matching Windows WorkingSetSize.
    stats.memoryBytes=static_cast<quint64>(residentPages)*static_cast<quint64>(pageSize);
    stats.valid=true;return stats;
#endif
}
} // namespace coredeck
