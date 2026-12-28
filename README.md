# vscpl1drv-vector

![License](https://img.shields.io/badge/license-MIT-blue.svg)
[![Windows](https://github.com/grodansparadis/vscpl1drv-vector/actions/workflows/build-windows.yml/badge.svg?branch=master)](https://github.com/grodansparadis/vscpl1drv-vector/actions/workflows/build-windows.yml?query=branch%3Amaster+is%3Asuccess)
[![Project Status: Active](https://www.repostatus.org/badges/latest/active.svg)](https://www.repostatus.org/#active)

**Documentation:** <https://grodansparadis.github.io/vscpl1drv-vector/>

A VSCP Level I ([CANAL](https://grodansparadis.github.io/vscp-doc-canal))
driver for the CAN interfaces of [Vector Informatik](https://www.vector.com)
(VN1610, VN1630, VN1640, VN5620, VN7610, CANcaseXL, the virtual channels of
the Vector driver, ...). The VSCP daemon, VSCP Works, vscp-cli, the VSCP
simulator and any other CANAL host can use a Vector interface with it.

* Windows (x64 and x86), through the Vector **XL Driver Library**
  (`vxlapi64.dll` / `vxlapi.dll`). Vector supplies no such library for
  Linux; there, use the Vector SocketCAN driver and the VSCP SocketCAN
  support instead.
* Any CAN channel of the Vector driver (`can0` - `can63`, as Qt's
  `vectorcan` plugin), 10 kbit/s to 1 Mbit/s, standard and extended ids and
  remote frames.
* **CAN FD**: up to 64 data bytes and bit rate switch, with a data bit rate
  of up to 8 Mbit/s.
* Listen only, receiving own frames and the bus state (warning, passive,
  bus off) in the CANAL status. Several programs can share a channel; the
  first one sets the bit rate.
* The XL library is loaded when the driver opens a channel: the driver
  builds without the Vector SDK.
* The whole CANAL API (1.0.6) plus the CAN FD functions (1.1), with
  blocking calls, filter/mask, statistics and status. Made from
  [vscpl1drv-template](https://github.com/grodansparadis/vscpl1drv-template).

This version replaces the old driver. The configuration string is new; see
[Configuration and flags](docs/configure.md).

## Install the Vector software

Install the *Vector Driver Setup* for the interface and the *XL Driver
Library* from [Vector](https://www.vector.com). Assign the channels to an
application in *Vector Hardware Config* if needed. If `vxlapi64.dll` is not
on the `PATH`, give its path in the configuration.

## Build

```bat
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

`-A Win32` builds the 32-bit driver for 32-bit hosts. See
[Build](docs/build.md). The tests use a stand-in for the XL library; no
interface is needed. (The driver and its tests also build on Linux, for
development.)

## Configuration

```
channel;bitrate;data-bitrate;library;queue-size
```

All parts are optional: the channel (`can0` - `can63`, the global channel
index of the Vector driver; default `can0`), the bit rate in kbit/s
(default 125), the CAN FD data bit rate in kbit/s (default 2000), the path
of the XL library and the size of the receive queue (default 1000). Flags:
bit 0 listen only, bit 1 CAN FD, bit 2 receive own frames. See
[Configuration and flags](docs/configure.md).

```bat
vscp-dump -i canal --driver vscpl1drv-vector.dll --driver-config "can0;125"
```

## Download

Click the Windows badge above to see the successful runs and download a
build from a run page: `vscpl1drv-vector-windows-x64` and `-windows-x86`.
Each has a `SHA256SUMS-<artifact>` file.

## Documentation

Read it at <https://grodansparadis.github.io/vscpl1drv-vector/>. The [docs](docs/README.md) folder (a docsify site): overview, configuration,
how the driver works, the CANAL API, building and testing.

## License

MIT, see [LICENSE](LICENSE). Changes are listed in
[README_CHANGES.md](README_CHANGES.md). Vector and VN are trademarks of
Vector Informatik GmbH; this driver is not made by Vector Informatik.

Copyright (C) 2000-2026 Ake Hedman, Grodans Paradis AB.

## Manual as PDF

The whole manual is available as a PDF:
[vscpl1drv-vector.pdf](https://github.com/grodansparadis/vscpl1drv-vector/releases/download/docs-latest/vscpl1drv-vector.pdf) (latest, made from the docs on master).
Every release includes the PDF manual of its own version, made by the
**PDF manual** workflow; see [docs/tools/README.md](docs/tools/README.md).
