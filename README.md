# Makai: A C++20 3D (+"2D") application & game framework library

<div align="center">

<p>

![Logo](etc/branding/logo-v1b-small.png)

</p>


<p>

[![Windows CI](https://github.com/LasagnaCake/Makai/actions/workflows/windows.yml/badge.svg)](https://github.com/LasagnaCake/Makai/actions/workflows/windows.yml)
[![Linux CI](https://github.com/LasagnaCake/Makai/actions/workflows/linux.yml/badge.svg)](https://github.com/LasagnaCake/Makai/actions/workflows/linux.yml)

</p>
<img src="https://badges.ws/handmade"/>
<img src="https://badges.ws/badge?logo=cplusplus&color=00599C&value=C%2B%2B%2020"/>
<img src="https://badges.ws/badge?color=8800FF&value=purple"/>
<p>

<p>

[<img src="https://badges.ws/github/l/LasagnaCake/Makai"/>](https://github.com/LasagnaCake/Makai/)
[<img src="https://badges.ws/github/release/LasagnaCake/Makai"/>](https://github.com/LasagnaCake/Makai/)
[<img src="https://badges.ws/github/last-commit/LasagnaCake/Makai"/>](https://github.com/LasagnaCake/Makai/)
[<img src="https://badges.ws/github/repo-size/LasagnaCake/Makai"/>](https://github.com/LasagnaCake/Makai/)
[<img src="https://badges.ws/github/contributors/LasagnaCake/Makai"/>](https://github.com/LasagnaCake/Makai/)

</p>

<p>

**Official implementor of:**

</p>

<p>

[<img src="https://badges.ws/badge?color=blue&value=Anima%20Runtime%20(ART)"/>](https://animart.dev/)
[<img src="https://badges.ws/badge?color=blue&value=Breve"/>](https://animart.dev/)
[<img src="https://badges.ws/badge?color=blue&value=Minima"/>](https://animart.dev/)

</p>

</div>

## Table of contents

- [Overview](#Overview)
- - [Main Features](#Main-Features)
- - [Subsystems](#Subsystems)
- - [Future](#Future)
- [Supported Operating Systems](#Supported-Operating-Systems)
- [Requirements](#Requirements)
- - [Windows](#Windows)
- - [Linux](#Linux)
- [How to Use](#How-to-Use)
- - [Note](#Note)
- [Libraries Used](#Libraries-Used)
- [Documentation](#Documentation)
- [TODO](#TODO)

## Overview

A C++20 3D application & game framework (with support for "Pseudo-2D"),
built on top of SDL2 & OpenGL.

Things you'll find here:

### Main Features

- **Main implementation of Anima RunTime (ART) and ART's official language compilers (Breve, Minima)** (Via `Makai::Lang::Anima::V2` namespace)
- **Custom standard library, purpose-build for ease of use and portability** (Via `CTL` namespace, but also accessible directly in `Makai`)

### Subsystems

- Networking (Via `Makai::Net` namespace)
- Graphical rendering (2D, 3D, text, etc.) (Via `Makai::Graph` namespace)
- Audio, sound & music (Via `Makai::Audio` namespace)
- GJK-based 2D & 3D collision testing (Via `Makai::Collision` namespace)
- Window & input handling (Via `Makai::App` class && `Makai::Input` namespace)
- Filesystem handling (Via `Makai::File` namespace)
- Pack file format handling (Via `Makai::Pack` namespace)
- Multiprocessing (Via `Makai::MP` namespace)
- Other utilities (encoding/decoding, JSON & FLOW support, etc.)

### Future

- Image processing (Via `Makai::Image` namespace)
- Video processing (Via `Makai::Video` namespace)
 
## Supported operating systems

- 64-bit Windows

No plans to support 32-bit systems.

## Requirements

### Windows

> [!important]
> **This library does not currently support clang/LLVM!**

- GCC (13+) via MinGW (MSYS (Recommended), Cygwin, TDM-GCC) 
- Make
- `unzip` utility

#### Optional packages

- 7-zip: Only required for packing library releases.

#### Installing via MSYS2

If using MSYS, all of them must be installed via pacman:

```
For toolchain (GCC): pacman -S mingw-w64-x86_64-toolchain
For make: pacman -S make
For unzip: pacman -S unzip
For 7-zip: p7zip

In a single line: pacman -S mingw-w64-x86_64-toolchain make p7zip unzip
```

### Linux

> [!note]
> If using the library on linux, your code must be linked against `libSDL2.so`, `libOpenCL.so`, and `libcurl.so` for both *lite* and *full* versions.

- GCC (13+) 
- Make
- libgl1-mesa-dev
- libopencl1
- libcurl
- unzip
- 7z

## How to use

For the old system, se the `legacy-system` branch.

### Building from scratch

1. Clone the repository (or just download it);
2. Enter the repository via command line (whichever has GCC);
3. Run `make it`;
  - If not on windows, set your OS via the `os` option.
  - If you'd like to not pack in the non-header-only libraries together, you can passs in `lite=1` as an argument. 
4. Done! The result is located in the generated `output/` folder.

> [!note]
> If `../../../lib/xml2json/[...]: warning: floating constant exceeds range of 'float' [-Woverflow]` appears while compiling for release, ignore it - it's a third-party library issue.

### Using the library

1. Use the appropriate library version, depending on whether it is in debug mode, or release mode.

### Note

## Dependencies

In older versions of the framework, these libraries came bundled inside the main ones.

Since version 2.0, there is a version of Makai that comes without some libraries. Those that are not included in this "lite" version are marked in the table below with an asterisk (\*). **Some libraries are not bundled whatsoever depending on the operating system**, and for that, see the requirements for your respective OS.

Inclusion of these on your project are not required, and **strictly forbidden** (except OpenGL, which is **required**).
Since a version of (most of) them are bundled[^1], including your own version of those *will* cause issues.

| Name       | Purpose                                             | Bundled?                                            |
|:----------:|-----------------------------------------------------|:---------------------------------------------------:|
| SDL2       | Window & Input handling                             | \*Yes (Lib file[^3])                                |
| GL3W       | OpenGL Wrangling                                    | Yes ("Implementation" file[^6])                     |
| GLAD       | OpenGL Wrangling                                    | Yes ("Implementation" file[^6])                     |
| OpenGL     | Graphics backend                                    | No                                                  |
| OpenCL     | Multiprocessing backend                             | \*Yes (Lib file[^3])                                |
| miniaudio  | Audio backend                                       | Yes (Implementation file[^2])                       |
| SDL2_Net   | TCP/UDP backend                                     | \*Yes (Lib file[^3])                                |
| cURL       | Networking backend                                  | \*Yes (Lib file[^3])                                |
| stb_image  | Image loading                                       | Yes (Implementation file[^2])                       |
| xml2json   | XML-to-JSON conversion                              | Modified version only used internally, not required |
| json2xml   | JSON-to-XML conversion                              | Modified version only used internally, not required |
| CryptoPP   | Encryption, decryption, compression & decompression | \*Yes (Lib file[^3])                                |

\* Only bundled in the "full" library package, not the "lite" version. May vary between OSes.

## Documentation

(Most of) the API is documented. Should be able to be generated via doxygen (TODO: figure out that).

In the meantime, you can read the headers directly.

## Bugs & issues

See [Issues](Issues.txt).

## TODO

See [TODO](docs/changes/TODO.md).

[^1]: I.E. specified bundled libraries.

[^2]: Implementation part of header-only libraries. Implementations are located under `src/new/impl/`. 

[^3]: Either the contents of `.a` files, or the `.o` file associated with it.

[^4]: "Pure" header-only libraries.

[^6]: A copy of the source file is located in the `src/new/impl/` folder, and is compiled when all other program parts are.
