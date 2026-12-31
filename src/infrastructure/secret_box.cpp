#include "infrastructure/secret_box.h"

#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/rand.h>

#include <QByteArrayView>
#include <QStringDecoder>

#include <memory>

namespace coredeck {
namespace {
constexpr int NonceSize = 12;
constexpr int TagSize = 16;
constexpr auto Prefix = "enc:v1:";

using CipherContext = std::unique_ptr<EVP_CIPHER_CTX, decltype(&EVP_CIPHER_CTX_free)>;

QString fail(QString* error, const QString& message)
{
    if (error)
        *error = message;
    return {};
}

bool decodeBase64Strict(const QByteArray& encoded, QByteArray* decoded)
{
    const auto value = QByteArray::fromBase64Encoding(encoded, QByteArray::AbortOnBase64DecodingErrors);
    if (value.decodingStatus != QByteArray::Base64DecodingStatus::Ok)
        return false;
    if (value.decoded.toBase64() != encoded)
        return false;
    *decoded = value.decoded;
    return true;
}
}

SecretBox::SecretBox(const QByteArray& key) : key_(key) {}

SecretBox::~SecretBox()
{
    if (!key_.isEmpty())
        OPENSSL_cleanse(key_.data(), static_cast<size_t>(key_.size()));
}

bool SecretBox::looksEncrypted(const QString& stored)
{
    // Reserve the entire envelope namespace, case-insensitively and after
    // trimming. A damaged prefix must not downgrade ciphertext to legacy data.
    return stored.trimmed().startsWith(QStringLiteral("enc:"), Qt::CaseInsensitive);
}

QString SecretBox::seal(const QString& plaintext, QString* error) const
{
    if (plaintext.isEmpty())
        return QStringLiteral("{}");
    if (!valid())
        return fail(error, QStringLiteral("Credential encryption key must contain exactly 32 bytes."));

    QByteArray nonce(NonceSize, Qt::Uninitialized);
    if (RAND_bytes(reinterpret_cast<unsigned char*>(nonce.data()), NonceSize) != 1)
        return fail(error, QStringLiteral("OpenSSL could not generate a credential nonce."));

    QByteArray input = plaintext.toUtf8();
    QByteArray ciphertext(input.size() + TagSize, Qt::Uninitialized);
    int produced = 0;
    int finalProduced = 0;
    CipherContext context(EVP_CIPHER_CTX_new(), EVP_CIPHER_CTX_free);
    if (!context ||
        EVP_EncryptInit_ex(context.get(), EVP_aes_256_gcm(), nullptr, nullptr, nullptr) != 1 ||
        EVP_CIPHER_CTX_ctrl(context.get(), EVP_CTRL_GCM_SET_IVLEN, NonceSize, nullptr) != 1 ||
        EVP_EncryptInit_ex(context.get(), nullptr, nullptr,
                           reinterpret_cast<const unsigned char*>(key_.constData()),
                           reinterpret_cast<const unsigned char*>(nonce.constData())) != 1 ||
        EVP_EncryptUpdate(context.get(), reinterpret_cast<unsigned char*>(ciphertext.data()),
                          &produced, reinterpret_cast<const unsigned char*>(input.constData()),
                          input.size()) != 1 ||
        EVP_EncryptFinal_ex(context.get(),
                            reinterpret_cast<unsigned char*>(ciphertext.data()) + produced,
                            &finalProduced) != 1) {
        OPENSSL_cleanse(input.data(), static_cast<size_t>(input.size()));
        OPENSSL_cleanse(ciphertext.data(), static_cast<size_t>(ciphertext.size()));
        return fail(error, QStringLiteral("OpenSSL AES-256-GCM encryption failed."));
    }

    produced += finalProduced;
    QByteArray tag(TagSize, Qt::Uninitialized);
    if (EVP_CIPHER_CTX_ctrl(context.get(), EVP_CTRL_GCM_GET_TAG, TagSize, tag.data()) != 1) {
        OPENSSL_cleanse(input.data(), static_cast<size_t>(input.size()));
        OPENSSL_cleanse(ciphertext.data(), static_cast<size_t>(ciphertext.size()));
        OPENSSL_cleanse(tag.data(), static_cast<size_t>(tag.size()));
        return fail(error, QStringLiteral("OpenSSL could not retrieve the credential authentication tag."));
    }
    ciphertext.resize(produced);
    ciphertext.append(tag);
    OPENSSL_cleanse(input.data(), static_cast<size_t>(input.size()));
    OPENSSL_cleanse(tag.data(), static_cast<size_t>(tag.size()));
    return QStringLiteral("enc:v1:%1:%2")
        .arg(QString::fromLatin1(nonce.toBase64()), QString::fromLatin1(ciphertext.toBase64()));
}

QString SecretBox::open(const QString& stored, QString* error) const
{
    if (!looksEncrypted(stored))
        return stored;
    if (!stored.startsWith(QLatin1String(Prefix)))
        return fail(error, QStringLiteral("Unsupported encrypted credential envelope version."));
    if (!valid())
        return fail(error, QStringLiteral("Credential encryption key must contain exactly 32 bytes."));

    const QString payload = stored.mid(QStringLiteral("enc:v1:").size());
    const qsizetype separator = payload.indexOf(QLatin1Char(':'));
    if (separator <= 0 || payload.indexOf(QLatin1Char(':'), separator + 1) >= 0)
        return fail(error, QStringLiteral("Encrypted credential envelope is malformed."));

    QByteArray nonce;
    QByteArray ciphertextAndTag;
    if (!decodeBase64Strict(payload.left(separator).toLatin1(), &nonce) ||
        !decodeBase64Strict(payload.mid(separator + 1).toLatin1(), &ciphertextAndTag) ||
        nonce.size() != NonceSize || ciphertextAndTag.size() < TagSize) {
        return fail(error, QStringLiteral("Encrypted credential envelope has invalid nonce or ciphertext encoding."));
    }

    const int ciphertextSize = ciphertextAndTag.size() - TagSize;
    QByteArray plaintext(ciphertextSize + 1, Qt::Uninitialized);
    int produced = 0;
    int finalProduced = 0;
    CipherContext context(EVP_CIPHER_CTX_new(), EVP_CIPHER_CTX_free);
    const bool initialized = context &&
        EVP_DecryptInit_ex(context.get(), EVP_aes_256_gcm(), nullptr, nullptr, nullptr) == 1 &&
        EVP_CIPHER_CTX_ctrl(context.get(), EVP_CTRL_GCM_SET_IVLEN, NonceSize, nullptr) == 1 &&
        EVP_DecryptInit_ex(context.get(), nullptr, nullptr,
                           reinterpret_cast<const unsigned char*>(key_.constData()),
                           reinterpret_cast<const unsigned char*>(nonce.constData())) == 1;
    const bool updated = initialized &&
        EVP_DecryptUpdate(context.get(), reinterpret_cast<unsigned char*>(plaintext.data()),
                          &produced,
                          reinterpret_cast<const unsigned char*>(ciphertextAndTag.constData()),
                          ciphertextSize) == 1;
    const bool tagSet = updated &&
        EVP_CIPHER_CTX_ctrl(context.get(), EVP_CTRL_GCM_SET_TAG, TagSize,
                            ciphertextAndTag.data() + ciphertextSize) == 1;
    const bool authenticated = tagSet &&
        EVP_DecryptFinal_ex(context.get(),
                            reinterpret_cast<unsigned char*>(plaintext.data()) + produced,
                            &finalProduced) == 1;
    if (!authenticated) {
        OPENSSL_cleanse(plaintext.data(), static_cast<size_t>(plaintext.size()));
        return fail(error, QStringLiteral("Encrypted credential authentication failed (wrong key or corrupted data)."));
    }

    plaintext.resize(produced + finalProduced);
    QStringDecoder decoder(QStringDecoder::Utf8);
    const QString result = decoder.decode(QByteArrayView(plaintext));
    const bool invalidUtf8 = decoder.hasError();
    OPENSSL_cleanse(plaintext.data(), static_cast<size_t>(plaintext.size()));
    if (invalidUtf8)
        return fail(error, QStringLiteral("Authenticated credential payload is not valid UTF-8."));
    return result;
}

} // namespace coredeck
