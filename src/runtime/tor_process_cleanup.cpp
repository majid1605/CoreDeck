#include "runtime/tor_process_cleanup.h"

#include <QDir>
#include <QFileInfo>
#include <QSet>
#include <QThread>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <tlhelp32.h>
#else
#include <cerrno>
#include <csignal>
#include <unistd.h>
#endif

namespace coredeck {
namespace {

QString normalizedPath(const QString& path) {
    const QFileInfo info(path);
    const QString canonical = info.canonicalFilePath();
    return QDir::cleanPath(canonical.isEmpty() ? info.absoluteFilePath() : canonical);
}

bool hasWhitespace(const QString& value) {
    for (const QChar ch : value) if (ch.isSpace()) return true;
    return false;
}

} // namespace

QStringList TorProcessCleanup::terminateMatchingExecutables(
    const QStringList& executablePaths, int gracefulTimeoutMs) {
    QSet<QString> targets;
    for (const QString& path : executablePaths) {
        if (path.trimmed().isEmpty()) continue;
        const QString normalized = normalizedPath(path);
        if (!normalized.isEmpty())
#ifdef Q_OS_WIN
            targets.insert(normalized.toCaseFolded());
#else
            targets.insert(normalized);
#endif
    }
    if (targets.isEmpty()) return {};

    QStringList stopped;
#ifdef Q_OS_WIN
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) return stopped;
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    if (Process32FirstW(snapshot, &entry)) {
        do {
            if (entry.th32ProcessID == GetCurrentProcessId()) continue;
            HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_TERMINATE | SYNCHRONIZE,
                                         FALSE, entry.th32ProcessID);
            if (!process) continue;
            wchar_t imagePath[32768]{};
            DWORD length = static_cast<DWORD>(std::size(imagePath));
            const bool queried = QueryFullProcessImageNameW(process, 0, imagePath, &length);
            const QString image = queried ? normalizedPath(QString::fromWCharArray(imagePath, static_cast<int>(length))) : QString();
            if (!image.isEmpty() && targets.contains(image.toCaseFolded())) {
                if (TerminateProcess(process, 0)) {
                    WaitForSingleObject(process, static_cast<DWORD>(qMax(0, gracefulTimeoutMs)));
                    stopped.append(QStringLiteral("%1 (PID %2)")
                        .arg(QFileInfo(image).fileName()).arg(entry.th32ProcessID));
                }
            }
            CloseHandle(process);
        } while (Process32NextW(snapshot, &entry));
    }
    CloseHandle(snapshot);
#else
    QDir procDirectory(QStringLiteral("/proc"));
    const QStringList entries = procDirectory.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString& entry : entries) {
        bool ok = false;
        const qint64 pid = entry.toLongLong(&ok);
        if (!ok || pid <= 1 || pid == static_cast<qint64>(getpid())) continue;
        const QString procExe = QStringLiteral("/proc/%1/exe").arg(pid);
        const QString imagePath = QFileInfo(procExe).symLinkTarget();
        if (imagePath.isEmpty()) continue;
        QString image = imagePath;
        if (image.endsWith(QStringLiteral(" (deleted)"))) image.chop(10);
        if (!targets.contains(normalizedPath(image))) continue;
        if (::kill(static_cast<pid_t>(pid), SIGTERM) != 0 && errno != ESRCH) continue;
        QElapsedTimer timer;
        timer.start();
        while (timer.elapsed() < qMax(0, gracefulTimeoutMs)
               && ::kill(static_cast<pid_t>(pid), 0) == 0)
            QThread::msleep(20);
        if (::kill(static_cast<pid_t>(pid), 0) == 0)
            ::kill(static_cast<pid_t>(pid), SIGKILL);
        stopped.append(QStringLiteral("%1 (PID %2)")
            .arg(QFileInfo(image).fileName()).arg(pid));
    }
#endif
    return stopped;
}

} // namespace coredeck
