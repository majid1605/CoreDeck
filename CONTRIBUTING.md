# Contributing to CoreDeck

Thank you for your interest in contributing to CoreDeck!

## Getting Started

1. Fork the repository
2. Clone your fork: `git clone https://github.com/your-username/CoreDeck.git`
3. Add upstream: `git remote add upstream https://github.com/majid1605/CoreDeck.git`
4. Create a feature branch: `git checkout -b feature/your-feature-name`

## Development Environment

### Requirements
- CMake 3.21+
- Ninja build system
- Qt 6.4+ (Quick, Qml, QuickControls2, QuickDialogs2, Sql, Network, Gui; Test when BUILD_TESTING=ON)
- C++20 compiler (GCC 11+, Clang 13+, MSVC 2022)
- patchelf (Linux, for portable deployment)

### Arch Linux
```bash
sudo pacman -S --needed base-devel cmake ninja qt6-base qt6-declarative patchelf
```

### Ubuntu/Debian
```bash
sudo apt-get install cmake ninja-build g++ qt6-base-dev qt6-declarative-dev libqt6sql6-sqlite patchelf
```

## Building

```bash
# Debug build with sanitizers
cmake --preset debug
cmake --build --preset debug

# Release build
cmake --preset release
cmake --build --preset release

# Portable build (assembles dist/CoreDeck-Portable/)
cmake --preset release-portable
cmake --build --preset release-portable
```

## Testing

```bash
# Run all tests
ctest --preset release --output-on-failure

# Run specific test
ctest --preset release -R test_name --output-on-failure

# Verbose output
ctest --preset release --output-on-failure --verbose
```

## Code Style

- C++20, Qt 6 coding conventions
- clang-format for formatting (`.clang-format`)
- clang-tidy for static analysis (`.clang-tidy`)
- Run `cmake --build build/release --target clang-format` to check formatting

## QML Guidelines

- Pure QML/Qt Quick — no Qt Widgets
- Use `CoreDeck` module imports
- Follow existing component patterns in `src/ui/qml/components/`
- Design tokens from `Theme.qml` singleton
- No `Qt.rect()` — use individual margin/padding properties
- Responsive layouts using breakpoints from `Main.qml`

## Commit Messages

Use conventional commits:
```
type(scope): description

[optional body]

[optional footer]
```

Types: `feat`, `fix`, `refactor`, `docs`, `test`, `chore`, `build`, `ci`

## Pull Requests

1. Ensure all tests pass
2. Ensure code is formatted (`clang-format`)
3. Update documentation if needed
4. Reference related issues
5. Keep PRs focused and reasonably sized

## Reporting Issues

Use the GitHub issue templates. Include:
- CoreDeck version / commit hash
- Platform (Linux/Windows, Qt version)
- Steps to reproduce
- Expected vs actual behavior
- Relevant logs (run with `QT_LOGGING_RULES="*.debug=true"`)

## License

By contributing, you agree that your contributions will be licensed under the MIT License.