# Build

CMake 3.16 or later and a C++17 compiler are needed. The VSCP sources (for
`canal.h`) are fetched by CMake with FetchContent, pinned to a commit and
checked with SHA256 — see `cmake/dependencies.cmake`. The Vector SDK is not
needed: the XL Driver Library is loaded at run time. pandoc is needed for the man page (optional).

## Windows

Visual Studio 2022 with *Desktop development with C++*:

```bat
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
cmake --install build --config Release --prefix C:\vscp
```

`-A Win32` builds a 32-bit DLL for 32-bit hosts.

## Using a local VSCP checkout

```bash
cmake -S . -B build -DFETCHCONTENT_SOURCE_DIR_VSCP=../vscp
```

## Ready built drivers

Every push builds the driver in GitHub Actions. Click a badge in the README
and download the artifact from a successful run:

| Artifact | Platform |
| :------- | :------- |
| `vscpl1drv-vector-windows-x64`, `-windows-x86` | Windows |

Each artifact has a `SHA256SUMS-<artifact>` file to check it with.

## Linux (development)

The driver and its tests also build on Linux with CMake and a C++17
compiler, against the stand-in library. Vector does not supply the XL
Driver Library for Linux; there, use the Vector SocketCAN driver.
