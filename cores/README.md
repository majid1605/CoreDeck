# External core binaries

This directory is reserved for third-party core executables. CoreDeck source builds do not download or bundle executable binaries automatically.

## Xray (currently supported)

The current Xray adapter checks these locations in order:

1. The file specified by `COREDECK_XRAY_PATH`.
2. `<CoreDeck application directory>/cores/xray` on Linux/macOS, or `<CoreDeck application directory>/cores/xray.exe` on Windows.
3. The executable named `xray` / `xray.exe` found through the system `PATH`.

For a build in the repository, the application directory is normally `build/`. Create the directory and copy the matching platform binary:

```text
build/
  coredeck
  cores/
    xray
```

On Linux, make it executable:

```bash
mkdir -p build/cores
cp /path/to/xray build/cores/xray
chmod +x build/cores/xray
```

On Windows, place `xray.exe` in `build/cores/`.

You can alternatively set an absolute path before launching CoreDeck:

```bash
COREDECK_XRAY_PATH=/absolute/path/to/xray ./build/coredeck
```

## sing-box (not supported by the runtime yet)

The project has not implemented a sing-box adapter, config builder/validator, or process integration. Placing a sing-box binary in this directory will not make it selectable or runnable. Do not rename sing-box to `xray`; the formats and command-line interfaces are different.

## Distribution and licensing

Do not commit downloaded executable binaries to this source repository. Use binaries from their official release channels, verify their checksums/signatures where published, and comply with each core's license. Future packaging and in-app core management will handle platform-specific installation separately.
