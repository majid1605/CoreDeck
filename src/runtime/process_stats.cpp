#include "runtime/process_stats.h"
#include <QFile>
#include <QTextStream>
#include <QDir>
#include <unistd.h>
#include <sys/sysinfo.h>

namespace coredeck {

static long g_clockTicks = sysconf(_SC_CLK_TCK);
static quint64 g_prevTotalTime = 0;
static quint64 g_prevProcessTime = 0;
static bool g_firstCall = true;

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
    if (!g_firstCall && totalTime > g_prevTotalTime && processTime >= g_prevProcessTime) {
        double totalDelta = static_cast<double>(totalTime - g_prevTotalTime);
        double processDelta = static_cast<double>(processTime - g_prevProcessTime);
        stats.cpuPercent = (processDelta / totalDelta) * 100.0;
    }
    g_firstCall = false;
    g_prevTotalTime = totalTime;
    g_prevProcessTime = processTime;
    
    // Memory in bytes (vsize is in pages, typically 4KB)
    long pageSize = sysconf(_SC_PAGESIZE);
    if (pageSize > 0) {
        stats.memoryBytes = vsize * static_cast<quint64>(pageSize);
    }
    
    stats.valid = true;
    return stats;
}

} // namespace coredeck