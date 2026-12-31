#pragma once

#include <QByteArray>
#include <QString>

namespace coredeck {

// Loads the existing 256-bit credential key from the operating-system store.
// This function is read-only and never creates a key.
[[nodiscard]] QByteArray loadCredentialKey(QString* error = nullptr);

// Creates a key only when the OS store confirms that no key exists. Existing
// keys are never replaced, and the stored value is verified after creation.
[[nodiscard]] QByteArray ensureCredentialKey(QString* error = nullptr);

} // namespace coredeck
