# Test and use

## The tests

```bash
ctest --test-dir build --output-on-failure
```

| Test | What it checks |
| :--- | :------------- |
| `driver` | `tests/test-driver.cpp` loads the built library, finds every CANAL function by name and checks them against `fake-vxlapi`, a stand-in for the XL Driver Library whose channels can0 and can1 are wired together and which, like the real library, gives init access to the first port of a channel only, keeps classic and CAN FD ports apart, confirms sent frames to the sender and answers chip state requests: invalid configurations and bit rates, a library that can not be loaded, a missing channel, frames both ways, standard, extended and remote frames, a second port without init access, 300 frames in order, filter/mask, bit rate changes, bus state, closing while another thread waits, `xlOpenDriver` / `xlCloseDriver` once per process, CAN FD (64 bytes, bit rate switch, valid lengths, classic frames on an FD channel), and the flags. |
| `update_version` | The version updater used by the *Update version* workflow. |

## Try it with vscp-cli

```bat
vscp-dump -i canal --driver vscpl1drv-vector.dll --driver-config "can0;125"
```

## Use it in the VSCP daemon

```json
"drivers": {
  "level1": [
    {
      "enable": true,
      "name": "vector",
      "config": "can0;125",
      "flags": 0,
      "translation": 0,
      "path": "C:\\vscp\\drivers\\level1\\vscpl1drv-vector.dll",
      "guid": "FF:FF:FF:FF:FF:FF:FF:F5:00:00:00:00:00:00:00:00"
    }
  ]
}
```

## Use it in VSCP Works

* As a VSCP connection: add a *CANAL* connection with this driver.
* As a raw CAN bus: add a *Raw CAN* connection with this driver as a CANAL
  driver, or with the Qt CAN bus plugin `vectorcan`.
