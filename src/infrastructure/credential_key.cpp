#include "infrastructure/credential_key.h"

#include "infrastructure/storage_paths.h"

#include <QDir>
#include <QFile>
#include <QFileDevice>
#include <QFileInfo>
#include <QProcess>
#include <QLockFile>
#include <QStandardPaths>

#include <openssl/crypto.h>
#include <openssl/rand.h>

#ifdef Q_OS_MACOS
#  include <CoreFoundation/CoreFoundation.h>
#  include <Security/Security.h>
#endif
#ifdef Q_OS_WIN
#  include <windows.h>
#  include <wincrypt.h>
#endif

namespace coredeck {
namespace {
constexpr auto kService = "org.coredeck.CoreDeck.credentials";
constexpr auto kAccount = "v1";
#ifdef Q_OS_WIN
constexpr BYTE kEntropyBytes[] = {'C','o','r','e','D','e','c','k','-','C','R','E','D','-','v','1'};
#endif
void setError(QString* error, const QString& message) { if (error) *error = message; }
QString windowsKeyPath() {
    return QDir(StoragePaths::dataDirectory()).filePath(QStringLiteral("secrets/credentials.key.dpapi"));
}
QByteArray loadPlatformKey(bool* missing, QString* error)
{
    if (missing) *missing = false;
#ifdef Q_OS_LINUX
    const QString executable = QStandardPaths::findExecutable(QStringLiteral("secret-tool"));
    if (executable.isEmpty()) {
        setError(error, QStringLiteral("Credential encryption requires secret-tool and an unlocked Linux Secret Service. No key-file fallback is permitted."));
        return {};
    }
    // secret-tool lookup can return an empty result for both a missing item
    // and some inaccessible/locked-item cases. Never interpret that ambiguity
    // as permission to create a replacement key: secret-tool store updates an
    // item with matching attributes. Probe item existence first, explicitly
    // requesting unlock so an inaccessible existing item is not mistaken for
    // an absent one.
    QProcess probe;
    probe.start(executable, {QStringLiteral("search"), QStringLiteral("--all"),
        QStringLiteral("--unlock"), QStringLiteral("application"), QString::fromLatin1(kService),
        QStringLiteral("key"), QString::fromLatin1(kAccount)});
    if (!probe.waitForStarted(3000) || !probe.waitForFinished(7000)) {
        if (probe.state() != QProcess::NotRunning) { probe.kill(); probe.waitForFinished(); }
        setError(error, QStringLiteral("The Linux Secret Service did not respond while checking for the credential key."));
        return {};
    }
    QByteArray probeOutput = probe.readAllStandardOutput();
    QByteArray probeError = probe.readAllStandardError();
    const bool probeSucceeded = probe.exitStatus() == QProcess::NormalExit && probe.exitCode() == 0;
    const bool itemFound = !probeOutput.isEmpty() || !probeError.isEmpty();
    OPENSSL_cleanse(probeOutput.data(), static_cast<size_t>(probeOutput.size()));
    OPENSSL_cleanse(probeError.data(), static_cast<size_t>(probeError.size()));
    if (!probeSucceeded) {
        setError(error, QStringLiteral("The Linux Secret Service could not determine whether the CoreDeck credential key exists; refusing to create or replace it."));
        return {};
    }
    if (!itemFound) {
        if (missing) *missing = true;
        setError(error, QStringLiteral("The CoreDeck credential key is not present in the Linux Secret Service."));
        return {};
    }

    QProcess process;
    process.start(executable, {QStringLiteral("lookup"), QStringLiteral("application"),
        QString::fromLatin1(kService), QStringLiteral("key"), QString::fromLatin1(kAccount)});
    if (!process.waitForStarted(3000) || !process.waitForFinished(7000)) {
        if (process.state() != QProcess::NotRunning) { process.kill(); process.waitForFinished(); }
        setError(error, QStringLiteral("The Linux Secret Service did not respond while loading the credential key."));
        return {};
    }
    QByteArray encoded = process.readAllStandardOutput().trimmed();
    QByteArray processError = process.readAllStandardError();
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        OPENSSL_cleanse(encoded.data(), static_cast<size_t>(encoded.size()));
        OPENSSL_cleanse(processError.data(), static_cast<size_t>(processError.size()));
        setError(error, QStringLiteral("The Linux Secret Service could not load the existing CoreDeck credential key; refusing to replace it."));
        return {};
    }
    OPENSSL_cleanse(processError.data(), static_cast<size_t>(processError.size()));
    auto decoded = QByteArray::fromBase64Encoding(encoded, QByteArray::AbortOnBase64DecodingErrors);
    const bool validEncoding = decoded.decodingStatus == QByteArray::Base64DecodingStatus::Ok &&
        decoded.decoded.size() == 32 && decoded.decoded.toBase64() == encoded;
    OPENSSL_cleanse(encoded.data(), static_cast<size_t>(encoded.size()));
    if (!validEncoding) {
        OPENSSL_cleanse(decoded.decoded.data(), static_cast<size_t>(decoded.decoded.size()));
        setError(error, QStringLiteral("The Linux Secret Service returned an invalid CoreDeck credential key."));
        return {};
    }
    QByteArray key = decoded.decoded;
    OPENSSL_cleanse(decoded.decoded.data(), static_cast<size_t>(decoded.decoded.size()));
    return key;
#elif defined(Q_OS_MACOS)
    CFStringRef service = CFStringCreateWithCString(kCFAllocatorDefault, kService, kCFStringEncodingUTF8);
    CFStringRef account = CFStringCreateWithCString(kCFAllocatorDefault, kAccount, kCFStringEncodingUTF8);
    if (!service || !account) {
        if (service) CFRelease(service); if (account) CFRelease(account);
        setError(error, QStringLiteral("Cannot prepare the macOS Keychain credential lookup.")); return {};
    }
    CFMutableDictionaryRef query = CFDictionaryCreateMutable(kCFAllocatorDefault, 0,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    if (!query) {
        CFRelease(service); CFRelease(account);
        setError(error, QStringLiteral("Cannot allocate the macOS Keychain credential lookup.")); return {};
    }
    CFDictionarySetValue(query, kSecClass, kSecClassGenericPassword);
    CFDictionarySetValue(query, kSecAttrService, service);
    CFDictionarySetValue(query, kSecAttrAccount, account);
    CFDictionarySetValue(query, kSecReturnData, kCFBooleanTrue);
    CFDictionarySetValue(query, kSecMatchLimit, kSecMatchLimitOne);
    CFTypeRef result = nullptr;
    const OSStatus status = SecItemCopyMatching(query, &result);
    CFRelease(query); CFRelease(service); CFRelease(account);
    if (status == errSecItemNotFound) {
        if (missing) *missing = true;
        setError(error, QStringLiteral("The CoreDeck credential key is not present in macOS Keychain.")); return {};
    }
    if (status != errSecSuccess || !result || CFGetTypeID(result) != CFDataGetTypeID()) {
        if (result) CFRelease(result);
        setError(error, QStringLiteral("macOS Keychain could not load the CoreDeck credential key (status %1).").arg(status)); return {};
    }
    const CFDataRef data = static_cast<CFDataRef>(result);
    QByteArray key(reinterpret_cast<const char*>(CFDataGetBytePtr(data)), static_cast<qsizetype>(CFDataGetLength(data)));
    CFRelease(result);
    if (key.size() != 32) {
        OPENSSL_cleanse(key.data(), static_cast<size_t>(key.size()));
        setError(error, QStringLiteral("macOS Keychain returned invalid CoreDeck credential key material.")); return {};
    }
    return key;
#elif defined(Q_OS_WIN)
    const QString path = windowsKeyPath();
    const QFileInfo info(path);
    if (!info.exists()) {
        if (missing) *missing = true;
        setError(error, QStringLiteral("The DPAPI-protected CoreDeck credential key is not present.")); return {};
    }
    if (info.isSymLink() || !info.isFile() || info.size() <= 0 || info.size() > 64 * 1024) {
        setError(error, QStringLiteral("The DPAPI-protected CoreDeck credential key file is invalid or a symlink.")); return {};
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        setError(error, QStringLiteral("Cannot read the DPAPI-protected CoreDeck credential key.")); return {};
    }
    QByteArray protectedBytes = file.readAll();
    DATA_BLOB input{static_cast<DWORD>(protectedBytes.size()), reinterpret_cast<BYTE*>(protectedBytes.data())};
    DATA_BLOB entropy{static_cast<DWORD>(sizeof(kEntropyBytes)), const_cast<BYTE*>(kEntropyBytes)};
    DATA_BLOB output{};
    const BOOL ok = CryptUnprotectData(&input, nullptr, &entropy, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &output);
    OPENSSL_cleanse(protectedBytes.data(), static_cast<size_t>(protectedBytes.size()));
    if (!ok) {
        setError(error, QStringLiteral("Windows DPAPI could not unlock the CoreDeck credential key for this user.")); return {};
    }
    QByteArray key(reinterpret_cast<const char*>(output.pbData), static_cast<qsizetype>(output.cbData));
    SecureZeroMemory(output.pbData, output.cbData); LocalFree(output.pbData);
    if (key.size() != 32) {
        OPENSSL_cleanse(key.data(), static_cast<size_t>(key.size()));
        setError(error, QStringLiteral("Windows DPAPI returned invalid CoreDeck credential key material.")); return {};
    }
    return key;
#else
    setError(error, QStringLiteral("Secure credential storage is not implemented on this platform.")); return {};
#endif
}
bool storePlatformKey(const QByteArray& key, QString* error)
{
#ifdef Q_OS_LINUX
    const QString executable = QStandardPaths::findExecutable(QStringLiteral("secret-tool"));
    if (executable.isEmpty()) {
        setError(error, QStringLiteral("Credential encryption requires secret-tool and an unlocked Linux Secret Service.")); return false;
    }
    QProcess process;
    process.start(executable, {QStringLiteral("store"), QStringLiteral("--label=CoreDeck credentials key"),
        QStringLiteral("application"), QString::fromLatin1(kService), QStringLiteral("key"), QString::fromLatin1(kAccount)});
    if (!process.waitForStarted(3000)) {
        setError(error, QStringLiteral("Cannot start secret-tool to store the CoreDeck credential key.")); return false;
    }
    QByteArray encoded = key.toBase64();
    process.write(encoded); process.write("\n");
    OPENSSL_cleanse(encoded.data(), static_cast<size_t>(encoded.size()));
    process.closeWriteChannel();
    if (!process.waitForFinished(7000) || process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        if (process.state() != QProcess::NotRunning) { process.kill(); process.waitForFinished(); }
        setError(error, QStringLiteral("The Linux Secret Service refused to store the CoreDeck credential key.")); return false;
    }
    return true;
#elif defined(Q_OS_MACOS)
    CFStringRef service = CFStringCreateWithCString(kCFAllocatorDefault, kService, kCFStringEncodingUTF8);
    CFStringRef account = CFStringCreateWithCString(kCFAllocatorDefault, kAccount, kCFStringEncodingUTF8);
    CFDataRef secret = CFDataCreate(kCFAllocatorDefault, reinterpret_cast<const UInt8*>(key.constData()), static_cast<CFIndex>(key.size()));
    if (!service || !account || !secret) {
        if (service) CFRelease(service); if (account) CFRelease(account); if (secret) CFRelease(secret);
        setError(error, QStringLiteral("Cannot prepare the CoreDeck credential key for macOS Keychain.")); return false;
    }
    CFMutableDictionaryRef query = CFDictionaryCreateMutable(kCFAllocatorDefault, 0,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    if (!query) {
        CFRelease(service); CFRelease(account); CFRelease(secret);
        setError(error, QStringLiteral("Cannot allocate the macOS Keychain credential store query.")); return false;
    }
    CFDictionarySetValue(query, kSecClass, kSecClassGenericPassword);
    CFDictionarySetValue(query, kSecAttrService, service);
    CFDictionarySetValue(query, kSecAttrAccount, account);
    CFDictionarySetValue(query, kSecValueData, secret);
    CFDictionarySetValue(query, kSecAttrAccessible, kSecAttrAccessibleWhenUnlockedThisDeviceOnly);
    const OSStatus status = SecItemAdd(query, nullptr);
    CFRelease(query); CFRelease(service); CFRelease(account); CFRelease(secret);
    if (status != errSecSuccess) {
        setError(error, status == errSecDuplicateItem
            ? QStringLiteral("A CoreDeck credential key already exists in macOS Keychain; refusing to overwrite it.")
            : QStringLiteral("macOS Keychain refused to store the CoreDeck credential key (status %1).").arg(status)); return false;
    }
    return true;
#elif defined(Q_OS_WIN)
    const QString path = windowsKeyPath();
    const QString directory = QFileInfo(path).absolutePath();
    if (!QDir().mkpath(directory) ||
        !QFile::setPermissions(directory, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner)) {
        setError(error, QStringLiteral("Cannot create a private directory for the DPAPI-protected credential key.")); return false;
    }
    DATA_BLOB input{static_cast<DWORD>(key.size()), reinterpret_cast<BYTE*>(const_cast<char*>(key.constData()))};
    DATA_BLOB entropy{static_cast<DWORD>(sizeof(kEntropyBytes)), const_cast<BYTE*>(kEntropyBytes)};
    DATA_BLOB output{};
    if (!CryptProtectData(&input, L"CoreDeck credentials key", &entropy, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &output)) {
        setError(error, QStringLiteral("Windows DPAPI could not protect the CoreDeck credential key.")); return false;
    }
    QByteArray protectedBytes(reinterpret_cast<const char*>(output.pbData), static_cast<qsizetype>(output.cbData));
    SecureZeroMemory(output.pbData, output.cbData); LocalFree(output.pbData);
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::NewOnly)) {
        OPENSSL_cleanse(protectedBytes.data(), static_cast<size_t>(protectedBytes.size()));
        setError(error, QStringLiteral("Cannot create the DPAPI-protected CoreDeck credential key without overwriting an existing key."));
        return false;
    }
    if (file.write(protectedBytes) != protectedBytes.size()) {
        file.close();
        QFile::remove(path); // This path was created by this call, never an existing key.
        OPENSSL_cleanse(protectedBytes.data(), static_cast<size_t>(protectedBytes.size()));
        setError(error, QStringLiteral("Cannot completely write the DPAPI-protected CoreDeck credential key."));
        return false;
    }
    file.close();
    OPENSSL_cleanse(protectedBytes.data(), static_cast<size_t>(protectedBytes.size()));
    if (!QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner)) {
        QFile::remove(path); setError(error, QStringLiteral("Cannot restrict DPAPI-protected credential key permissions.")); return false;
    }
    return true;
#else
    setError(error, QStringLiteral("Secure credential storage is not implemented on this platform.")); return false;
#endif
}
}

QByteArray loadCredentialKey(QString* error)
{
    bool missing = false;
    QByteArray key = loadPlatformKey(&missing, error);
    if (key.size() != 32) {
        OPENSSL_cleanse(key.data(), static_cast<size_t>(key.size()));
        key.clear();
    } else if (error) error->clear();
    return key;
}

QByteArray ensureCredentialKey(QString* error)
{
    // Serialize first-key creation across concurrent CoreDeck processes. This is
    // only a coordination lock; the key itself remains exclusively in the OS store.
    const QString lockDirectory = QDir(StoragePaths::dataDirectory()).filePath(QStringLiteral("secrets"));
    if (!QDir().mkpath(lockDirectory)) {
        setError(error, QStringLiteral("Cannot create the private credential-key coordination directory."));
        return {};
    }
    QLockFile lock(QDir(lockDirectory).filePath(QStringLiteral("credentials.lock")));
    lock.setStaleLockTime(30000);
    if (!lock.tryLock(5000)) {
        setError(error, QStringLiteral("Another CoreDeck process is initializing the credential key; retry the operation."));
        return {};
    }

    bool missing = false;
    QString loadError;
    QByteArray key = loadPlatformKey(&missing, &loadError);
    if (key.size() == 32) { if (error) error->clear(); return key; }
    if (!missing) {
        setError(error, loadError.isEmpty()
            ? QStringLiteral("Could not load the existing CoreDeck credential key; refusing to replace it.") : loadError);
        return {};
    }
    key.resize(32);
    if (RAND_bytes(reinterpret_cast<unsigned char*>(key.data()), static_cast<int>(key.size())) != 1) {
        OPENSSL_cleanse(key.data(), static_cast<size_t>(key.size()));
        setError(error, QStringLiteral("OpenSSL could not generate a CoreDeck credential key.")); return {};
    }
    if (!storePlatformKey(key, error)) {
        OPENSSL_cleanse(key.data(), static_cast<size_t>(key.size())); return {};
    }
    QString verifyError;
    QByteArray stored = loadCredentialKey(&verifyError);
    const bool matches = stored.size() == key.size() &&
        CRYPTO_memcmp(stored.constData(), key.constData(), static_cast<size_t>(key.size())) == 0;
    OPENSSL_cleanse(stored.data(), static_cast<size_t>(stored.size()));
    if (!matches) {
        OPENSSL_cleanse(key.data(), static_cast<size_t>(key.size()));
        setError(error, QStringLiteral("The operating-system credential store did not return the key CoreDeck just stored: %1").arg(verifyError));
        return {};
    }
    if (error) error->clear();
    return key;
}
} // namespace coredeck
