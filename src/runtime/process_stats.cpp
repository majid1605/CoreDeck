#include "runtime/process_stats.h"
#include <QFile>
#include <QTextStream>
#include <QDir>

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
    ULARGE_INTEGER result{};
    result.LowPart = value.dwLowDateTime;
    result.HighPart = value.dwHighDateTime;
    return result.QuadPart;
}
quint64 g_previousSystemTime = 0;
quint64 g_previousProcessTime = 0;
bool g_firstCall = true;
}
#else
namespace {
quint64 g_previousTotalTime = 0;
quint64 g_previousProcessTime = 0;
bool g_firstCall = true;
}
#endif

ProcessStats getProcessStats(qint64 pid) {
    ProcessStats stats;
#ifdef Q_OS_WIN
    if (pid <= 0 || static_cast<quint64>(pid) > MAXDWORD)
        return stats;

    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ,
                                 FALSE, static_cast<DWORD>(pid));
    if (!process)
        return stats;

    FILETIME creationTime{}, exitTime{}, kernelTime{}, userTime{};
    FILETIME idleTime{}, systemKernelTime{}, systemUserTime{};
    PROCESS_MEMORY_COUNTERS_EX memory{};
    memory.cb = sizeof(memory);

    const bool processTimesOk = GetProcessTimes(process, &creationTime, &exitTime,
                                                &kernelTime, &userTime) != 0;
    const bool systemTimesOk = GetSystemTimes(&idleTime, &systemKernelTime,
                                              &systemUserTime) != 0;
    const bool memoryOk = GetProcessMemoryInfo(process,
        reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memory), sizeof(memory)) != 0;
    CloseHandle(process);

    if (!processTimesOk || !systemTimesOk || !memoryOk)
        return stats;

    const quint64 processTime = fileTimeValue(kernelTime) + fileTimeValue(userTime);
    const quint64 systemTime = fileTimeValue(systemKernelTime) + fileTimeValue(systemUserTime);
    if (!g_firstCall && systemTime > g_previousSystemTime &&
        processTime >= g_previousProcessTime) {
        const double systemDelta = static_cast<double>(systemTime - g_previousSystemTime);
        const double processDelta = static_cast<double>(processTime - g_previousProcessTime);
        stats.cpuPercent = (processDelta / systemDelta) * 100.0;
    }
    g_firstCall = false;
    g_previousSystemTime = systemTime;
    g_previousProcessTime = processTime;
    stats.memoryBytes = static_cast<quint64>(memory.WorkingSetSize);
    stats.valid = true;
    return stats;
#else
ProcessStats getProcessStats(qint64 pid) {
    ProcessStats stats;
    
    // Read /proc/<pid>/stat
    QString statPath = QString("/proc/%1/stat").arg(pid);
    QFile statFile(statPath);
    if (!statFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return stats;
    }
    
    QByteArray line = statFile.readLine();
    statFile.close();
    
    // Parse stat file - format: pid (comm) state ppid ...
    // We need: utime (14), stime (15), vsize (23)
    QList<QByteArray> parts = line.split(' ');
    if (parts.size() < 24) {
        return stats;
    }
    
    // Find the closing parenthesis of the command name
    int cmdEnd = line.indexOf(')');
    if (cmdEnd < 0) {
        return stats;
    }
    
    // After the command name, the fields start
    QString afterCmd = QString::fromLatin1(line.mid(cmdEnd + 1)).trimmed();
    QStringList fieldsStr = afterCmd.split(' ', Qt::SkipEmptyParts);
    if (fieldsStr.size() < 22) {
        return stats;
    }
    
    // Fields after command: state (0), ppid (1), ... utime (12), stime (13), ... vsize (21)
    bool ok1 = false, ok2 = false, ok3 = false;
    quint64 utime = fieldsStr[12].toULongLong(&ok1);
    quint64 stime = fieldsStr[13].toULongLong(&ok2);
    quint64 vsize = fieldsStr[21].toULongLong(&ok3);
    
    if (!ok1 || !ok2 || !ok3) {
        return stats;
    }
    
    quint64 processTime = utime + stime;
    
    // Get system total CPU time from /proc/stat
    QFile procStat("/proc/stat");
    quint64 totalTime = 0;
    if (procStat.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QByteArray cpuLine = procStat.readLine(); // first line is "cpu  ..."
        procStat.close();
        QList<QByteArray> cpuFields = cpuLine.trimmed().split(' ');
        if (cpuFields.size() >= 8) {
            for (int i = 1; i < cpuFields.size(); ++i) {
                totalTime += cpuFields[i].toULongLong();
            }
        }
    }
    
    // Calculate CPU percentage
    if (!g_firstCall && totalTime > g_previousTotalTime && processTime >= g_previousProcessTime) {
        double totalDelta = static_cast<double>(totalTime - g_previousTotalTime);
        double processDelta = static_cast<double>(processTime - g_previousProcessTime);
        stats.cpuPercent = (processDelta / totalDelta) * 100.0;
    }
    g_firstCall = false;
    g_previousTotalTime = totalTime;
    g_previousProcessTime = processTime;
    
    // Memory in bytes (vsize is in pages, typically 4KB)
    long pageSize = sysconf(_SC_PAGESIZE);
    if (pageSize > 0) {
        stats.memoryBytes = vsize * static_cast<quint64>(pageSize);
    }
    
    stats.valid = true;
    return stats;
#endif
}

} // namespace coredeck
