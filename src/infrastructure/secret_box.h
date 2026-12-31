#pragma once

#include <QByteArray>
#include <QString>

namespace coredeck {

// AES-256-GCM envelope for credential columns. The key comes from the operating
// system secret store, never from a file beside the database.
//
// Stored layout:  "enc:v1:" base64(nonce) ":" base64(ciphertext||tag)
// The prefix makes the migration idempotent and lets a reader tell an encrypted
// row from a legacy plaintext row without any schema change.
//
// open() contract:
//   success -> returns the plaintext, leaves *error untouched
//   failure -> returns an empty QString AND sets *error
class SecretBox final {
public:
    explicit SecretBox(const QByteArray& key);
    ~SecretBox();
    SecretBox(const SecretBox&) = delete;
    SecretBox& operator=(const SecretBox&) = delete;

    [[nodiscard]] QString seal(const QString& plaintext, QString* error = nullptr) const;
    [[nodiscard]] QString open(const QString& stored, QString* error = nullptr) const;

    [[nodiscard]] static bool looksEncrypted(const QString& stored);
    [[nodiscard]] bool valid() const noexcept { return key_.size() == 32; }

private:
    QByteArray key_;
};

} // namespace coredeck
