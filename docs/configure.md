# Configuration and flags

A host opens a CANAL driver with two values: a **configuration string** and
**flags**. Both are passed to `CanalOpen(const char *pDevice, unsigned long
flags)`. In the VSCP daemon they are `config` and `flags` in the driver's
entry, in vscp-cli `--driver-config` and `--flags`.

## Configuration string

A semicolon separated list. All parts are optional; numbers are decimal or
hex with `0x`.

```
channel;bitrate;data-bitrate;library;queue-size
```

| Part | Range | Default | Description |
| :--- | :---- | :------ | :---------- |
| `channel` | `can0`-`can63`, or 0-63 | `can0` | The global channel index of the Vector driver, as listed by *Vector Hardware Config* and as Qt's `vectorcan` plugin names the channels. |
| `bitrate` | 10-1000 | 125 | Bit rate in kbit/s. Also accepted in bit/s (125000). Common rates: 10, 20, 50, 100, 125, 250, 500, 800, 1000. |
| `data-bitrate` | the bit rate - 12000 | 2000 | CAN FD data phase bit rate in kbit/s (flag bit 1). Also accepted in bit/s. |
| `library` | path | `vxlapi64.dll` (`vxlapi.dll` for a 32-bit driver) | The XL Driver Library. Without a folder it is searched for the way Windows does. |
| `queue-size` | 1-1000000 | 1000 | Frames the receive queue holds. Frames that arrive when it is full are counted as overruns. |

CAN FD bit timing is computed for an 80 MHz clock, as Qt's `vectorcan`
plugin does.

Examples:

| String | Flags | Means |
| :----- | :---: | :---- |
| *(empty)* | 0 | `can0` at 125 kbit/s |
| `can1;500` | 0 | Channel 1 at 500 kbit/s |
| `can0;500;2000` | 2 | CAN FD, 500 kbit/s and 2 Mbit/s |
| `can2;250;;D:\drivers\vxlapi64.dll` | 0 | The library from a folder that is not on the `PATH` |

An invalid string, a library that can not be loaded, or a channel that is
not there makes `CanalOpen` fail and return 0.

### Sharing a channel

Several programs (or several `CanalOpen`) can use the same channel. Only the
first one gets *init access* and sets the bit rate, the CAN FD timing and
listen only; the others use the channel as it is configured, and
`CanalSetBaudrate` returns `CANAL_ERROR_NOT_SUPPORTED` for them.

`CanalSetBaudrate` changes the bit rate of an open channel: the channel goes
off the bus, gets the new bit rate and goes on the bus again. It takes
kbit/s, bit/s or the `CANAL_BAUD_...` codes of `canal.h`.

## Flags

| Bit | Value | Description |
| :-: | :---: | :---------- |
| 0 | 1 | Listen only: the channel's transceiver is set silent and never sends, not even acknowledges. `CanalSend` returns `CANAL_ERROR_NOT_SUPPORTED`. |
| 1 | 2 | CAN FD: open the channel for CAN FD with the data bit rate (XL interface version 4). Classic frames can be sent and received too. |
| 2 | 4 | Receive own frames: frames sent on this handle are received on it too. |

## Bus state

The driver asks the interface for its chip state four times a second.
`CanalGetStatus` reports it in `channel_status` (`CANAL_STATUS_ACTIVE`,
`..._BUS_WARN`, `..._PASSIVE`, `..._BUS_OFF`). `CanalGetStatistics` counts
the times the bus reached the warning level (`cntBusWarnings`), bus off
(`cntBusOff`) and overruns.

## Filter and mask

`CanalSetFilter` and `CanalSetMask` select the received frames by id. A frame
is received when

```
((id XOR filter) AND mask) == 0
```

that is, the bits that are one in the mask must be equal in the id and the
filter. The default mask 0 receives everything. The filter is applied in the
driver.

## Driver information

`CanalGetDriverInfo` returns an XML description of the configuration string
and the flags (`src/driverinfo.h`). VSCP Works uses it to show a dialog for
them.
