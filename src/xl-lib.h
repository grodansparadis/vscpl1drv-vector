// xl-lib.h
//
// The XL Driver Library of Vector Informatik (vxlapi64.dll / vxlapi.dll),
// loaded at run time. Only the parts this driver uses. The types and values
// are those of vxlapi.h (structures packed to one byte).
//
// This file is part of the VSCP (https://www.vscp.org)
// SPDX-License-Identifier: MIT
// Copyright (C) 2000-2026 Ake Hedman, Grodans Paradis AB <info@grodansparadis.com>
//

#ifndef XL_LIB_H
#define XL_LIB_H

#include <cstdint>
#include <string>

#ifdef _WIN32
#define XL_CALL __stdcall
#else
#define XL_CALL
#endif

namespace xl {

typedef uint64_t XLaccess;     // Channel mask, 1 << channel index
typedef int16_t XLstatus;
typedef int32_t XLportHandle;  // long on Windows
typedef void *XLhandle;

const XLportHandle XL_INVALID_PORTHANDLE = -1;

#pragma pack(push, 1)

/// s_xl_can_msg (32 bytes)
struct s_xl_can_msg {
  uint32_t id; // XL_CAN_EXT_MSG_ID for extended ids
  uint16_t flags;
  uint16_t dlc;
  uint64_t res1;
  uint8_t data[8];
  uint64_t res2;
};

/// s_xl_chip_state (8 bytes)
struct s_xl_chip_state {
  uint8_t busStatus; // XL_CHIPSTAT_*
  uint8_t txErrorCounter;
  uint8_t rxErrorCounter;
  uint8_t chipState;
  uint32_t flags;
};

/// XLevent, the classic CAN event (48 bytes)
struct XLevent {
  uint8_t tag;
  uint8_t chanIndex;
  uint16_t transId;
  uint16_t portHandle;
  uint8_t flags;
  uint8_t reserved;
  uint64_t timeStamp;
  union {
    s_xl_can_msg msg;
    s_xl_chip_state chipState;
    uint8_t raw[32];
  } tagData;
};

/// XL_CAN_EV_RX_MSG (96 bytes)
struct XL_CAN_EV_RX_MSG {
  uint32_t id;
  uint32_t flags; // XL_CAN_RXMSG_FLAG_*
  uint32_t crc;
  uint8_t reserved1[12];
  uint16_t totalBitCnt;
  uint8_t dlc;
  uint8_t reserved[5];
  uint8_t data[64];
};

/// XL_CAN_EV_CHIP_STATE
struct XL_CAN_EV_CHIP_STATE {
  uint8_t busStatus;
  uint8_t txErrorCounter;
  uint8_t rxErrorCounter;
  uint8_t reserved;
  uint32_t reserved0;
};

/// XLcanRxEvent, the CAN FD receive event (128 bytes)
struct XLcanRxEvent {
  uint32_t size;
  uint16_t tag;
  uint16_t channelIndex;
  uint32_t userHandle;
  uint16_t flagsChip;
  uint16_t reserved0;
  uint64_t reserved1;
  uint64_t timeStamp;
  union {
    uint8_t raw[96];
    XL_CAN_EV_RX_MSG canRxOkMsg;
    XL_CAN_EV_CHIP_STATE canChipState;
  } tagData;
};

/// XL_CAN_TX_MSG
struct XL_CAN_TX_MSG {
  uint32_t id;
  uint32_t flags; // XL_CAN_TXMSG_FLAG_*
  uint8_t dlc;
  uint8_t reserved[7];
  uint8_t data[64];
};

/// XLcanTxEvent, the CAN FD transmit event
struct XLcanTxEvent {
  uint16_t tag;
  uint16_t transId;
  uint8_t channelIndex;
  uint8_t reserved[3];
  union {
    XL_CAN_TX_MSG canMsg;
  } tagData;
};

/// XLcanFdConf
struct XLcanFdConf {
  uint32_t arbitrationBitRate;
  uint32_t sjwAbr;
  uint32_t tseg1Abr;
  uint32_t tseg2Abr;
  uint32_t dataBitRate;
  uint32_t sjwDbr;
  uint32_t tseg1Dbr;
  uint32_t tseg2Dbr;
  uint8_t reserved;
  uint8_t options;
  uint8_t reserved1[2];
  uint32_t reserved2;
};

#pragma pack(pop)

static_assert(sizeof(s_xl_can_msg) == 32, "s_xl_can_msg");
static_assert(sizeof(XLevent) == 48, "XLevent");
static_assert(sizeof(XLcanRxEvent) == 128, "XLcanRxEvent");
static_assert(sizeof(XLcanTxEvent) == 88, "XLcanTxEvent");
static_assert(sizeof(XLcanFdConf) == 40, "XLcanFdConf");

// XLstatus
const XLstatus XL_SUCCESS            = 0;
const XLstatus XL_ERR_QUEUE_IS_EMPTY = 10;
const XLstatus XL_ERR_QUEUE_IS_FULL  = 11;
const XLstatus XL_ERR_INVALID_ACCESS = 112;

// Interface versions of xlOpenPort
const uint32_t XL_INTERFACE_VERSION    = 3; // Classic CAN (XLevent)
const uint32_t XL_INTERFACE_VERSION_V4 = 4; // CAN FD (XLcanRxEvent / XLcanTxEvent)

const uint32_t XL_BUS_TYPE_CAN         = 0x00000001;
const uint32_t XL_ACTIVATE_RESET_CLOCK = 8;

// XLevent.tag
const uint8_t XL_RECEIVE_MSG  = 0x01;
const uint8_t XL_CHIP_STATE   = 0x04;
const uint8_t XL_TRANSMIT_MSG = 0x0a;

// XLcanRxEvent.tag / XLcanTxEvent.tag
const uint16_t XL_CAN_EV_TAG_RX_OK      = 0x0400;
const uint16_t XL_CAN_EV_TAG_CHIP_STATE = 0x0409;
const uint16_t XL_CAN_EV_TAG_TX_MSG     = 0x0440;

const uint32_t XL_CAN_EXT_MSG_ID = 0x80000000;

// s_xl_can_msg.flags
const uint16_t XL_CAN_MSG_FLAG_ERROR_FRAME  = 0x01;
const uint16_t XL_CAN_MSG_FLAG_OVERRUN      = 0x02;
const uint16_t XL_CAN_MSG_FLAG_REMOTE_FRAME = 0x10;
const uint16_t XL_CAN_MSG_FLAG_TX_COMPLETED = 0x40; // An own frame
const uint16_t XL_CAN_MSG_FLAG_TX_REQUEST   = 0x80;

// XL_CAN_TX_MSG.flags
const uint32_t XL_CAN_TXMSG_FLAG_EDL = 0x0001; // CAN FD
const uint32_t XL_CAN_TXMSG_FLAG_BRS = 0x0002;
const uint32_t XL_CAN_TXMSG_FLAG_RTR = 0x0010;

// XL_CAN_EV_RX_MSG.flags
const uint32_t XL_CAN_RXMSG_FLAG_EDL = 0x0001;
const uint32_t XL_CAN_RXMSG_FLAG_BRS = 0x0002;
const uint32_t XL_CAN_RXMSG_FLAG_ESI = 0x0004;
const uint32_t XL_CAN_RXMSG_FLAG_RTR = 0x0010;
const uint32_t XL_CAN_RXMSG_FLAG_EF  = 0x0200; // Error frame

// Bus status of the chip state events
const uint8_t XL_CHIPSTAT_BUSOFF        = 0x01;
const uint8_t XL_CHIPSTAT_ERROR_PASSIVE = 0x02;
const uint8_t XL_CHIPSTAT_ERROR_WARNING = 0x04;
const uint8_t XL_CHIPSTAT_ERROR_ACTIVE  = 0x08;

// xlCanSetChannelOutput modes
const int XL_OUTPUT_MODE_SILENT = 0;
const int XL_OUTPUT_MODE_NORMAL = 1;

typedef XLstatus(XL_CALL *fnxlOpenDriver)(void);
typedef XLstatus(XL_CALL *fnxlCloseDriver)(void);
typedef XLstatus(XL_CALL *fnxlOpenPort)(XLportHandle *port, char *userName, XLaccess accessMask,
                                       XLaccess *permissionMask, uint32_t rxQueueSize, uint32_t interfaceVersion,
                                       uint32_t busType);
typedef XLstatus(XL_CALL *fnxlClosePort)(XLportHandle port);
typedef XLstatus(XL_CALL *fnxlActivateChannel)(XLportHandle port, XLaccess accessMask, uint32_t busType,
                                              uint32_t flags);
typedef XLstatus(XL_CALL *fnxlDeactivateChannel)(XLportHandle port, XLaccess accessMask);
typedef XLstatus(XL_CALL *fnxlCanSetChannelBitrate)(XLportHandle port, XLaccess accessMask, uint32_t bitrate);
typedef XLstatus(XL_CALL *fnxlCanSetChannelOutput)(XLportHandle port, XLaccess accessMask, int mode);
typedef XLstatus(XL_CALL *fnxlCanTransmit)(XLportHandle port, XLaccess accessMask, uint32_t *count, void *events);
typedef XLstatus(XL_CALL *fnxlReceive)(XLportHandle port, uint32_t *count, XLevent *events);
typedef XLstatus(XL_CALL *fnxlCanRequestChipState)(XLportHandle port, XLaccess accessMask);
typedef char *(XL_CALL *fnxlGetErrorString)(XLstatus status);
typedef XLstatus(XL_CALL *fnxlCanFdSetConfiguration)(XLportHandle port, XLaccess accessMask, XLcanFdConf *conf);
typedef XLstatus(XL_CALL *fnxlCanReceive)(XLportHandle port, XLcanRxEvent *event);
typedef XLstatus(XL_CALL *fnxlCanTransmitEx)(XLportHandle port, XLaccess accessMask, uint32_t count,
                                            uint32_t *sent, XLcanTxEvent *events);

/// The functions of the loaded library. The CAN FD functions are nullptr
/// in old libraries.
struct Api {
  fnxlOpenDriver xlOpenDriver;
  fnxlCloseDriver xlCloseDriver;
  fnxlOpenPort xlOpenPort;
  fnxlClosePort xlClosePort;
  fnxlActivateChannel xlActivateChannel;
  fnxlDeactivateChannel xlDeactivateChannel;
  fnxlCanSetChannelBitrate xlCanSetChannelBitrate;
  fnxlCanTransmit xlCanTransmit;
  fnxlReceive xlReceive;
  fnxlCanRequestChipState xlCanRequestChipState;
  fnxlGetErrorString xlGetErrorString;
  fnxlCanSetChannelOutput xlCanSetChannelOutput;     // Optional (listen only)
  fnxlCanFdSetConfiguration xlCanFdSetConfiguration; // Optional (CAN FD)
  fnxlCanReceive xlCanReceive;                       // Optional (CAN FD)
  fnxlCanTransmitEx xlCanTransmitEx;                 // Optional (CAN FD)
};

/*!
  Load the XL library and open its driver (xlOpenDriver), once for the
  process. Every successful call needs a release().
  @param path The library to load, empty for the default name
  @param err Why it failed
  @return The functions, or nullptr
*/
const Api *
acquire(const std::string &path, std::string &err);

/// Close the driver and unload the library after the last user
void
release(void);

/// Text for a status
std::string
errorText(XLstatus status);

/*!
  The bit timing for CAN FD with an 80 MHz clock (as Qt's vectorcan plugin):
  bit rates in bit/s. All zero if the bit rates are not usable.
*/
XLcanFdConf
fdConf(uint32_t arbitrationBitRate, uint32_t dataBitRate);

/// The CAN FD length of a DLC (0 - 15) and the other way
uint8_t
dlcToLength(uint8_t dlc);
uint8_t
lengthToDlc(uint8_t length);

} // namespace xl

#endif
