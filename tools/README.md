# Replacing Qt libraries on Windows

The Windows client dynamically links Qt, PySide and Shiboken. The Windows executable extracts its libraries at launch. To keep a separate, editable copy of the runtime, use the supplied [relinking tool](relink_qt.py).

## Prepare a local copy

Use Python 3.12 on Windows x64. Place the original [Windows 1.1.4 EXE](https://github.com/ericying111/CodexWatch-for-M5Stack-StopWatch-C152/releases/tag/v1.1.4) in the project root, open PowerShell there and run the following commands. For versions 1.1.0 through 1.1.3, substitute the matching EXE filename.

```powershell
py -3.12 -m venv .link-env
.\.link-env\Scripts\python.exe -m pip install PyInstaller==6.22.3
.\.link-env\Scripts\python.exe tools\relink_qt.py CodexWatch-1.1.4-win-x64.exe linked
```

The tool verifies the original EXE’s SHA-256 and writes to a new directory. The output directory must not already exist.

## Replace libraries and launch

1. Exit the original client from the system tray.
2. Replace the relevant DLLs, plugins or bindings under `linked\_internal\PySide6` or `linked\_internal\shiboken6` with ABI-compatible Windows x64 builds. Keep related libraries and plugins compatible with one another.
3. Run `linked\CodexWatch-linked.exe`. For 1.1.4, use a separate Windows test account, select a dedicated test installation folder and copy the matching `_internal` runtime beside the installed executable before opening it.

Use the official installer for updates. Repacking changes the file digest, so the publisher’s signed manifest no longer verifies the modified copy.

You may modify and replace the LGPL components and reverse engineer the application to debug those modifications. See the [third-party notices](../NOTICES/) and the [Qt dependency sources](https://github.com/ericying111/CodexWatch-for-M5Stack-StopWatch-C152/releases/download/v1.1.0/CodexWatch-Qt-Sources-6.10.3.zip).
