# Codex Watch 1.1.0, 1.1.1, 1.1.2, 1.1.3 and 1.1.4 for Windows x64

## Third-party software and library replacement

These notices accompany the Windows executable. Each third-party component remains under its own terms. The license texts in this directory apply to their identified components. They do not grant a general license to the CodexWatch application code.

### Qt, PySide6 and Shiboken6

This application uses Qt 6.10.3, PySide6 Essentials 6.10.3 and Shiboken6 6.10.3 from The Qt Company and their respective contributors under the GNU Lesser General Public License, version 3. Read [LGPL v3](common/LGPL-3.0.txt) together with [GPL v3](common/GPL-3.0.txt). The libraries are provided without warranty under those terms.

The Windows package contains Qt Core, Gui, Widgets, Network and Svg, the associated Python bindings, the Shiboken runtime, Qt translation files and Windows plugins for platforms, styles, input, image formats, SVG icons, network information and TLS. Separate libraries and plugins retain their respective licenses.

You may modify these LGPL libraries, replace them with compatible builds, and reverse engineer the combined application for debugging your modifications to the libraries. No application term restricts those rights. PyInstaller bundles the libraries in one file and extracts them at launch. The Qt DLLs, plugins and Python extension modules are loaded dynamically.

To use your own libraries, work on a copy of the release and follow [the replacement instructions](../tools/README.md) for [relink_qt.py](../tools/relink_qt.py). Prepare matching Windows x64 libraries with a compatible ABI and the same relative library and plugin names. Replace matching sets of Qt libraries, bindings and plugins together when required for compatibility. Run the rebuilt local copy from a separate directory. Repacking changes its digest. Official signed update checks apply only to official release artifacts.

See the bundled [Qt and Qt for Python third-party attributions](qt/Qt-6.10.3-third-party.txt), including the [CC0 dedication](common/CC0-1.0.txt) where indicated. The release materials provide the corresponding library sources and build support separately. The upstream projects also publish the [Qt source archives](https://download.qt.io/archive/qt/6.10/6.10.3/submodules/), [Qt for Python sources](https://download.qt.io/official_releases/QtForPython/pyside6/PySide6-6.10.3-src/pyside-setup-everywhere-src-6.10.3.tar.xz) and [Qt attribution index](https://doc.qt.io/qt-6.10/licenses-used-in-qt.html).

### Python and Windows runtime

| Component | Distribution information |
| --- | --- |
| CPython 3.12.14 and standard library | [Python Software Foundation and historical licenses](python/CPython-3.12.14.txt), including bundled notices. [Python project](https://www.python.org/) |
| pySerial 3.5 | Chris Liechti and contributors. [BSD 3-Clause](python/pySerial-3.5.txt). [Source](https://github.com/pyserial/pyserial/tree/v3.5) |
| CFFI 2.1.1 | [CFFI license](python/CFFI-2.1.1.txt). [Project](https://cffi.readthedocs.io/) |
| Expat 2.8.3, libffi and zlib 1.3.2 | [Expat](python/Expat-2.8.3.txt), [libffi](python/libffi.txt) and [zlib](python/Zlib-1.3.2.txt) notices |
| SQLite 3.53.1 | The SQLite authors dedicate the SQLite source to the [public domain](https://sqlite.org/copyright.html). |
| Compression and Unicode data | The Python license file includes the bzip2 notice. See [liblzma licensing](https://tukaani.org/xz/) and the [Unicode license](common/Unicode-3.0.txt). |
| PyInstaller 6.22.3 | [Bootloader license and distribution exception](python/PyInstaller-6.22.3.txt). [Upstream explanation](https://pyinstaller.org/en/stable/license.html) |
| Microsoft runtime components | Microsoft Visual C++ runtime and Universal CRT files remain subject to the applicable Microsoft redistributable terms. See the [Windows runtime distribution information](https://learn.microsoft.com/en-us/cpp/windows/redistributing-visual-cpp-files). |

### Cryptography

- [cryptography 51.0.1](https://cryptography.io/) is distributed under the [upstream license options](crypto/cryptography.txt). This distribution uses the [BSD 3-Clause license](crypto/cryptography-BSD.txt).
- The application includes the OpenSSL libraries supplied with CPython and the cryptography wheel. OpenSSL 3.5.8 and 4.1.1 are software of the OpenSSL Project Authors and contributors, under [Apache 2.0](common/Apache-2.0.txt). See [OpenSSL](https://openssl-library.org/).
- The [Rust dependency inventory](crypto/Rust-components.md) lists the upstream license choices recorded by the wheel. Additional terms include the [ASN.1 notices](crypto/Rust-ASN1.txt), [OpenSSL bindings license](crypto/Rust-OpenSSL.txt), [PEM license](crypto/Rust-PEM.txt), [LLVM exception](crypto/LLVM-exception.txt) and [Unicode license](common/Unicode-3.0.txt).

### Optional software rendering

The Qt package includes a Windows software OpenGL implementation with Mesa 11.2.2 and LLVM 3.6.2. See the [Mesa notice](qt/Mesa-11.2.2.txt) and the [LLVM notice](qt/LLVM-3.6.2.txt). The upstream projects publish the [Mesa source archive](https://archive.mesa3d.org/older-versions/11.x/11.2.2/mesa-11.2.2.tar.xz) and [LLVM source archive](https://releases.llvm.org/3.6.2/llvm-3.6.2.src.tar.xz).
