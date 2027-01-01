CoreDeck Portable
=================

Launch
------
Linux:   ./CoreDeck
Windows: double-click CoreDeck.cmd

The application binary and Qt runtime are stored under bin/. Imported QML
modules and platform plugins are deployed at the paths recorded in bin/qt.conf.
Keep bin/, its Qt plugin/QML directories and the root launcher together.

User data is stored in data/ beside the launcher:
  data/coredeck.db
  data/settings/                  portable application preferences
  data/instances/<instance-id>/   generated config, overrides and logs
  data/tor/                       Tor service state
  data/backups/

Keep the entire data/ directory when moving or backing up this installation.
The portable folder does not contain the operating-system credential key.

Credential storage
------------------
Server settings stored in SQLite are encrypted with AES-256-GCM. The
encryption key is stored outside the database and is bound to the current
operating-system user:

  Linux:   Secret Service via secret-tool
  Windows: DPAPI-protected key for the current Windows user

On Linux, install libsecret (which provides secret-tool) and have an unlocked
Secret Service provider available in the desktop session. GNOME Keyring is one
provider and can also be used from non-GNOME sessions. Without an accessible
keyring, creating or updating encrypted server credentials fails closed.

Older databases may contain legacy plaintext server settings. They remain
readable for compatibility and are encrypted when the server is next saved;
startup does not silently rewrite old rows.

Generated runtime config files need to pass credentials to the proxy core and
can contain plaintext secrets while on disk. CoreDeck restricts data/config
permissions to the current user where supported. Treat data/ and backups as
sensitive. Backup companion directories may include runtime config files and
logs. The credential-store key is never included in a backup. Restoring a
backup containing encrypted credentials requires the same OS key context.

Proxy cores and WARP
--------------------
Xray and sing-box are not bundled in this package. Install supported stable
versions through Tools > Core Manager, select an existing executable, or put
the executable in cores/ and select it. Core Manager verifies supported
upstream release metadata and SHA-256 digests for managed installs.

Cloudflare WARP uses CoreDeck's MASQUE integration with the verified,
version-pinned sing-box-lx runtime. Install/select sing-box-lx in Core Manager
before registering WARP or enabling WARP routing. MASQUE supports automatic
carrier selection, HTTP/3 over QUIC/UDP and HTTP/2 over TCP. A TCP endpoint
scan alone does not prove a working WARP tunnel; use the WARP exit-IP check
after connecting. The separate Aether runtime is not currently integrated
into this application.

Concord is optional and is not bundled. Obtain its official executable,
verify the upstream SHA-256 digest and select it in Core Manager.

Backups
-------
A backup consists of a SQLite snapshot and a companion directory named
<backup-name>.sqlite.files/. Keep both together. The companion directory may
contain Instance configuration/log directories, Tor state, application logs
and portable settings. Restore checks database integrity and verifies that
the current OS credential key can decrypt encrypted server credentials before
replacing data.

Build and test
--------------
The default COREDECK_BUILD_PORTABLE=ON assembles:
  build/dist/CoreDeck-Portable/

For a Linux source build, see the repository README for build dependencies
(including libsecret and a Secret Service provider). The GitHub Actions
portable-release workflow builds Linux x64 and Windows x64 archives, runs
CTest, checks the deployed Qt/QML layout and performs an offscreen GUI startup
smoke test. Temporary workflow artifacts expire; a tagged v* release
publishes the packages and SHA256SUMS.

License
-------
CoreDeck is MIT-licensed. Qt and any other dynamically deployed third-party
components have separate licenses and redistribution terms. Review the
applicable notices and the licenses/ directory before redistributing this
package. External proxy-core binaries are not included by default.
