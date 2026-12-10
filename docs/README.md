# vscpl1drv-vector

A VSCP Level I driver, a *CANAL driver*, for the CAN interfaces of
[Vector Informatik](https://www.vector.com). A CANAL driver is a shared
library with a small, fixed set of C functions — the
[CANAL API](https://grodansparadis.github.io/vscp-doc-canal) — that hosts
such as the VSCP daemon, VSCP Works, vscp-cli and the VSCP simulator load at
run time to talk to a CAN bus.

* Windows (x64 and x86), through the Vector XL Driver Library. On Linux,
  use the Vector SocketCAN driver instead.
* Any CAN channel of the Vector driver, classic CAN and CAN FD.
* Listen only, own frames, the bus state in the CANAL status; channels can
  be shared with other programs.
* The XL library is loaded at run time: no Vector SDK is needed to build
  the driver.
* All CANAL 1.0.6 functions plus the CAN FD functions of CANAL 1.1.
* Tested against a stand-in for the XL library, so the tests need no
  interface.

The driver was made from
[vscpl1drv-template](https://github.com/grodansparadis/vscpl1drv-template).
It replaces the old driver.

## Files

| File | What it is |
| :--- | :--------- |
| `src/canal-api.cpp` | The exported CANAL functions. They look up the driver object for a handle and call it. |
| `src/vector-driver.h/.cpp` | The driver object. The `HARDWARE` section at the end uses the XL Driver Library. |
| `src/xl-lib.h/.cpp` | The parts of the XL API the driver uses, loaded at run time, and the CAN FD timing. |
| `src/dynlib.h/.cpp` | Loads a shared library at run time. |
| `src/driverinfo.h` | The XML returned by `CanalGetDriverInfo`. |
| `src/version.h` | The driver version, also returned by `CanalGetDllVersion`. |
| `src/vscpl1drv-vector.def` | The export list of the Windows DLL. |
| `tests/test-driver.cpp` | Loads the built driver and tests the CANAL API. |
| `tests/fake-vxlapi.cpp` | A stand-in for the XL Driver Library. |
| `cmake/dependencies.cmake` | Fetches the VSCP sources (for `canal.h`). |
| `man/vscpl1drv-vector.1.md` | The man page. |

## License

MIT. Vector is a trademark of Vector Informatik GmbH; this driver is not
made by Vector Informatik.
