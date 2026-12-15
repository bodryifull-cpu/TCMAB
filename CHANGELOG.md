# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [0.1.0] - 2026-12-15

### Added
- Initial release of CopySAB.
- Classic Windows 10-style context menu for Windows 11 Explorer.
- Support for Windows 11 26H2 build 26300+ by blocking both modern context menu CLSIDs.
- WPF settings GUI (.NET 8) with IPC over named pipe.
- `copysab-loader` CLI for run/stop/status/install/uninstall operations.
- WiX v4 MSI installer with Active Setup auto-start.
- Built-in updater over HTTPS with SHA-256 and Authenticode verification.
- 48 C++ unit tests (googletest) and 10 C# unit tests (xUnit).

[0.1.0]: https://github.com/имя-репозитория/CopySAB/releases/tag/v0.1.0
