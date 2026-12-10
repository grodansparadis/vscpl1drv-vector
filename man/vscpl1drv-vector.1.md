% VSCPL1DRV-VECTOR(1) VSCP Level I driver
% Åke Hedman, Grodans Paradis AB
% December 2026

# NAME

vscpl1drv-vector - VSCP Level I (CANAL) driver for Vector Informatik CAN interfaces

# SYNOPSIS

**vscpl1drv-vector.dll** (Windows)

A CANAL driver. It is loaded by the VSCP daemon, VSCP Works, **vscp-cli**,
the VSCP simulator or any other program that uses the CANAL API. The host
passes a configuration string and flags to **CanalOpen**.

# DESCRIPTION

**vscpl1drv-vector** connects a CANAL host to a CAN channel of a Vector
Informatik interface (VN1610, VN1630, VN1640, VN5620, ...) or a virtual
channel of the Vector driver. It uses the XL Driver Library (*vxlapi64.dll*
or *vxlapi.dll*), which is loaded when a channel is opened and must be
installed with the Vector driver.

Classic CAN at 10 kbit/s to 1 Mbit/s and CAN FD with a data bit rate of up
to 8 Mbit/s, standard and extended ids and remote frames are supported.
Several programs can share a channel; the first one configures it.

# CONFIGURATION STRING

The configuration string is a semicolon separated list. All parts are
optional; numbers are decimal or hex (0x...).

    channel;bitrate;data-bitrate;library;queue-size

*channel*
:   *can0* to *can63* (or 0 to 63), the global channel index of the Vector
    driver as shown by Vector Hardware Config. Default *can0*.

*bitrate*
:   Bit rate in kbit/s, 10 to 1000, default 125. Also accepted in bit/s.

*data-bitrate*
:   CAN FD data bit rate in kbit/s, default 2000. Only used with flag bit 1.

*library*
:   Path of the XL Driver Library. Default *vxlapi64.dll* (*vxlapi.dll* for
    the 32-bit driver), searched for the way Windows does.

*queue-size*
:   Size of the receive queue in frames, 1 to 1000000, default 1000. Frames
    that arrive when the queue is full are counted as overruns.

An invalid configuration string, a library that can not be loaded or a
channel that is not there makes **CanalOpen** fail.

# FLAGS

Bit 0 (1)
:   Listen only: the transceiver is silent and never sends or acknowledges.

Bit 1 (2)
:   CAN FD. Without it **CanalSendFD** of an FD frame returns
    CANAL_ERROR_FD_SUPPORT.

Bit 2 (4)
:   Receive own frames.

# BUS STATE

The chip state is read four times a second. **CanalGetStatus** reports
active, bus warning, error passive or bus off; **CanalGetStatistics** counts
bus warnings and bus off.

# FILTER AND MASK

**CanalSetFilter** and **CanalSetMask** select the received frames by id. A
frame is received when ((id XOR filter) AND mask) is zero, that is, mask bits
that are one must match the filter. The default mask 0 receives everything.

# EXAMPLES

Configuration of the driver in the VSCP daemon:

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

Watch the bus with **vscp-dump**(1):

    vscp-dump -i canal --driver vscpl1drv-vector.dll --driver-config "can0;500;2000" --flags 2

# SEE ALSO

**vscpd**(8), **vscp-dump**(1), **vscp-send**(1)

The CANAL API: <https://grodansparadis.github.io/vscp-doc-canal>

The source code and the documentation:
<https://github.com/grodansparadis/vscpl1drv-vector>

# COPYRIGHT

Copyright 2000-2026 Åke Hedman, Grodans Paradis AB. MIT license. Vector is a
trademark of Vector Informatik GmbH; this driver is not made by Vector
Informatik.
