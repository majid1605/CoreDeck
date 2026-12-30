# Security Policy

## Supported versions

CoreDeck is pre-release software. Only the latest commit on master receives
security fixes. Check CMakeLists.txt for the current version number.

## Reporting a vulnerability

**Do not open a public GitHub issue for a security problem.**

1. Use GitHub's Private vulnerability reporting on this repository
   (Security -> Report a vulnerability), or
2. email **majid4073@gmail.com** with "[CoreDeck security]" in the subject.

Please include the affected file and commit, a minimal reproduction, and your
assessment of the impact. You will get an acknowledgement within 7 days and a
fix-or-status update within 30 days.

## Scope

- src/core/share_link_parser.cpp and src/core/subscription_payload_decoder.cpp
  — decode untrusted share links and subscription payloads.
- src/core/subscription_fetch_policy.h — anti-SSRF rules for subscription downloads.
- src/core/core_release_manager.cpp — downloads and installs core binaries.
- src/runtime/warp_manager.cpp — encrypted local WARP identity storage.
- src/infrastructure/ — SQLite persistence and backup/restore bundles.
- src/ui/qml/state/App.qml — QML-side network probes and JSON handling.

## Known limitations

We would rather state these than pretend they are solved:

- **Server credentials are stored in plain text.** UUIDs, passwords, private
  WireGuard keys and Shadowsocks passwords are written to settings_json in the
  SQLite database and to the generated config.json for each Instance. Only the
  Cloudflare WARP identity is encrypted (DPAPI on Windows, macOS Keychain, Linux
  Secret Service). Anyone who can read the data/ directory can read every
  server credential. We are working on encrypting it.
- **Subscription DNS names are not resolved or pinned.** Private, loopback and
  link-local addresses are rejected when written as literal IPs, and redirects are
  refused, but a hostname that resolves to a private address (or changes through
  DNS rebinding) remains a residual SSRF risk.
- **Subscription downloads over plain http are opt-in.** With
  Settings -> Subscriptions -> Allow insecure http subscription URLs enabled, the
  server list and subscription token travel unencrypted.
- **No code-signing or reproducible builds.**

## Hardening recommendations

- Keep the whole data/ directory on a file system only your user can read
  (the application already sets umask(0077) on start-up on Unix).
- Do not run CoreDeck on a shared or multi-user machine.
- Verify the SHA-256 digest of any core binary you install manually.
