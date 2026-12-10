// fake-vxlapi.cpp
//
// A stand-in for the Vector XL Driver Library for the tests. Channels 0 and
// 1 are wired together: a frame sent on one is received by the ports of the
// other. Like the real library, the first port of a channel gets init access
// (only it may set the bit rate), the classic functions only work on ports
// of interface version 3 and the CAN FD ones on version 4, the CAN FD
// configuration needs the channel off the bus, the sender gets its own frame
// back as a transmit event, and chip state requests are answered with chip
// state events. Functions named Fake* let the test look at and change the
// state.
//
// This file is part of the VSCP (https://www.vscp.org)
// SPDX-License-Identifier: MIT
// Copyright (C) 2000-2026 Ake Hedman, Grodans Paradis AB <info@grodansparadis.com>
//

#include "../src/xl-lib.h"

#include <cstring>
#include <deque>
#include <map>
#include <mutex>

#ifdef _WIN32
#define FAKE_EXPORT extern "C" // Exported by fake-vxlapi.def
#else
#define FAKE_EXPORT extern "C" __attribute__((visibility("default")))
#endif

using namespace xl;

namespace {

const XLstatus XL_ERR_WRONG_PARAMETER = 101;
const XLstatus XL_ERR_CHAN_IS_ONLINE  = 116;
const XLstatus XL_ERR_INVALID_PORT    = 118;
const XLstatus XL_ERR_HW_NOT_PRESENT  = 129;

// A frame on the bus
struct Frame {
  uint32_t id; // With XL_CAN_EXT_MSG_ID
  bool rtr, fd, brs;
  uint8_t length;
  uint8_t data[64];
};

// An event in a port's queue
struct Event {
  enum { RX, TX_ECHO, CHIP } kind;
  Frame frame;
  uint8_t busStatus;
};

struct Port {
  int channel;
  uint32_t version;
  bool init;   // Has init access
  bool active; // Activated by this port
  std::deque<Event> rx;
};

struct Channel {
  bool active        = false;
  uint32_t bitrate   = 0;
  uint32_t fdArb     = 0;
  uint32_t fdData    = 0;
  int output         = XL_OUTPUT_MODE_NORMAL;
  uint8_t busStatus  = XL_CHIPSTAT_ERROR_ACTIVE;
};

uint8_t
fakeDlcToLength(uint8_t dlc)
{
  static const uint8_t lengths[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 12, 16, 20, 24, 32, 48, 64 };
  return lengths[dlc & 0x0f];
}

uint8_t
fakeLengthToDlc(uint8_t length)
{
  for (uint8_t dlc = 0; dlc < 16; dlc++) {
    if (fakeDlcToLength(dlc) >= length) {
      return dlc;
    }
  }
  return 15;
}

std::mutex g_mutex;
int g_driverOpens = 0;
Channel g_ch[2];
std::map<XLportHandle, Port> g_ports;
XLportHandle g_nextPort = 1;

int
channelOf(XLaccess mask)
{
  if (1 == mask) {
    return 0;
  }
  if (2 == mask) {
    return 1;
  }
  return -1;
}

// A channel is on the bus while any of its ports has activated it
void
updateActive(int ch)
{
  bool any = false;
  for (auto &p : g_ports) {
    any = any || ((p.second.channel == ch) && p.second.active);
  }
  g_ch[ch].active = any;
}

void
deliver(XLportHandle from, const Frame &f)
{
  const int ch = g_ports[from].channel;
  for (auto &p : g_ports) {
    if ((p.second.channel == (ch ^ 1)) && g_ch[ch ^ 1].active && (f.fd ? (4 == p.second.version) : true)) {
      p.second.rx.push_back(Event{ Event::RX, f, 0 });
    }
  }
  g_ports[from].rx.push_back(Event{ Event::TX_ECHO, f, 0 });
}

} // namespace

FAKE_EXPORT XLstatus XL_CALL
xlOpenDriver(void)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  g_driverOpens++;
  return XL_SUCCESS;
}

FAKE_EXPORT XLstatus XL_CALL
xlCloseDriver(void)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  g_driverOpens--;
  return XL_SUCCESS;
}

FAKE_EXPORT XLstatus XL_CALL
xlOpenPort(XLportHandle *port, char *, XLaccess mask, XLaccess *permission, uint32_t, uint32_t version,
           uint32_t busType)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  const int ch = channelOf(mask);
  if ((ch < 0) || (XL_BUS_TYPE_CAN != busType) || ((3 != version) && (4 != version))) {
    *port = XL_INVALID_PORTHANDLE;
    return XL_ERR_HW_NOT_PRESENT;
  }
  bool init = (nullptr != permission) && (*permission & mask);
  for (auto &p : g_ports) {
    if ((p.second.channel == ch) && p.second.init) {
      init = false; // Another port has init access
    }
  }
  if (permission) {
    *permission = init ? mask : 0;
  }
  *port          = g_nextPort++;
  g_ports[*port] = Port{ ch, version, init, false, {} };
  return XL_SUCCESS;
}

FAKE_EXPORT XLstatus XL_CALL
xlClosePort(XLportHandle port)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  auto it = g_ports.find(port);
  if (it == g_ports.end()) {
    return XL_ERR_INVALID_PORT;
  }
  const int ch = it->second.channel;
  g_ports.erase(it);
  updateActive(ch);
  return XL_SUCCESS;
}

FAKE_EXPORT XLstatus XL_CALL
xlActivateChannel(XLportHandle port, XLaccess mask, uint32_t, uint32_t)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  if (!g_ports.count(port) || (channelOf(mask) != g_ports[port].channel)) {
    return XL_ERR_WRONG_PARAMETER;
  }
  g_ports[port].active = true;
  updateActive(g_ports[port].channel);
  return XL_SUCCESS;
}

FAKE_EXPORT XLstatus XL_CALL
xlDeactivateChannel(XLportHandle port, XLaccess mask)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  if (!g_ports.count(port) || (channelOf(mask) != g_ports[port].channel)) {
    return XL_ERR_WRONG_PARAMETER;
  }
  g_ports[port].active = false;
  updateActive(g_ports[port].channel);
  return XL_SUCCESS;
}

FAKE_EXPORT XLstatus XL_CALL
xlCanSetChannelBitrate(XLportHandle port, XLaccess mask, uint32_t bitrate)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  if (!g_ports.count(port) || (channelOf(mask) != g_ports[port].channel)) {
    return XL_ERR_WRONG_PARAMETER;
  }
  if (!g_ports[port].init) {
    return XL_ERR_INVALID_ACCESS;
  }
  g_ch[g_ports[port].channel].bitrate = bitrate;
  return XL_SUCCESS;
}

FAKE_EXPORT XLstatus XL_CALL
xlCanSetChannelOutput(XLportHandle port, XLaccess mask, int mode)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  if (!g_ports.count(port) || (channelOf(mask) != g_ports[port].channel)) {
    return XL_ERR_WRONG_PARAMETER;
  }
  if (!g_ports[port].init) {
    return XL_ERR_INVALID_ACCESS;
  }
  g_ch[g_ports[port].channel].output = mode;
  return XL_SUCCESS;
}

FAKE_EXPORT XLstatus XL_CALL
xlCanFdSetConfiguration(XLportHandle port, XLaccess mask, XLcanFdConf *conf)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  if (!g_ports.count(port) || (channelOf(mask) != g_ports[port].channel) || (4 != g_ports[port].version)) {
    return XL_ERR_WRONG_PARAMETER;
  }
  if (!g_ports[port].init) {
    return XL_ERR_INVALID_ACCESS;
  }
  Channel &c = g_ch[g_ports[port].channel];
  if (c.active) {
    return XL_ERR_CHAN_IS_ONLINE;
  }
  if ((0 == conf->arbitrationBitRate) || (0 == conf->tseg1Abr) || (0 == conf->tseg2Dbr)) {
    return XL_ERR_WRONG_PARAMETER;
  }
  c.fdArb  = conf->arbitrationBitRate;
  c.fdData = conf->dataBitRate;
  return XL_SUCCESS;
}

FAKE_EXPORT XLstatus XL_CALL
xlCanTransmit(XLportHandle port, XLaccess mask, uint32_t *count, void *events)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  if (!g_ports.count(port) || (channelOf(mask) != g_ports[port].channel) || (3 != g_ports[port].version)) {
    return XL_ERR_WRONG_PARAMETER;
  }
  const Channel &c = g_ch[g_ports[port].channel];
  if (!c.active || (XL_OUTPUT_MODE_SILENT == c.output)) {
    return 12; // XL_ERR_TX_NOT_POSSIBLE
  }
  XLevent *ev = (XLevent *) events;
  for (uint32_t i = 0; i < *count; i++) {
    if ((XL_TRANSMIT_MSG != ev[i].tag) || (ev[i].tagData.msg.dlc > 8)) {
      return XL_ERR_WRONG_PARAMETER;
    }
    Frame f;
    std::memset(&f, 0, sizeof(f));
    f.id     = ev[i].tagData.msg.id;
    f.rtr    = ev[i].tagData.msg.flags & XL_CAN_MSG_FLAG_REMOTE_FRAME;
    f.length = (uint8_t) ev[i].tagData.msg.dlc;
    std::memcpy(f.data, ev[i].tagData.msg.data, 8);
    deliver(port, f);
  }
  return XL_SUCCESS;
}

FAKE_EXPORT XLstatus XL_CALL
xlCanTransmitEx(XLportHandle port, XLaccess mask, uint32_t count, uint32_t *sent, XLcanTxEvent *events)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  if (!g_ports.count(port) || (channelOf(mask) != g_ports[port].channel) || (4 != g_ports[port].version)) {
    return XL_ERR_WRONG_PARAMETER;
  }
  const Channel &c = g_ch[g_ports[port].channel];
  if (!c.active || (XL_OUTPUT_MODE_SILENT == c.output)) {
    return 12;
  }
  for (uint32_t i = 0; i < count; i++) {
    const XL_CAN_TX_MSG &m = events[i].tagData.canMsg;
    if ((XL_CAN_EV_TAG_TX_MSG != events[i].tag) || (m.dlc > 15) || (!(m.flags & XL_CAN_TXMSG_FLAG_EDL) && (m.dlc > 8))) {
      return XL_ERR_WRONG_PARAMETER;
    }
    Frame f;
    std::memset(&f, 0, sizeof(f));
    f.id     = m.id;
    f.rtr    = m.flags & XL_CAN_TXMSG_FLAG_RTR;
    f.fd     = m.flags & XL_CAN_TXMSG_FLAG_EDL;
    f.brs    = m.flags & XL_CAN_TXMSG_FLAG_BRS;
    f.length = fakeDlcToLength(m.dlc);
    std::memcpy(f.data, m.data, 64);
    deliver(port, f);
  }
  *sent = count;
  return XL_SUCCESS;
}

FAKE_EXPORT XLstatus XL_CALL
xlReceive(XLportHandle port, uint32_t *count, XLevent *ev)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  if (!g_ports.count(port) || (3 != g_ports[port].version)) {
    return XL_ERR_WRONG_PARAMETER;
  }
  Port &p = g_ports[port];
  if (p.rx.empty()) {
    *count = 0;
    return XL_ERR_QUEUE_IS_EMPTY;
  }
  const Event e = p.rx.front();
  p.rx.pop_front();
  std::memset(ev, 0, sizeof(*ev));
  if (Event::CHIP == e.kind) {
    ev->tag                      = XL_CHIP_STATE;
    ev->tagData.chipState.busStatus = e.busStatus;
  }
  else {
    ev->tag                = XL_RECEIVE_MSG;
    ev->tagData.msg.id     = e.frame.id;
    ev->tagData.msg.dlc    = e.frame.length;
    ev->tagData.msg.flags  = (e.frame.rtr ? XL_CAN_MSG_FLAG_REMOTE_FRAME : 0) |
                            ((Event::TX_ECHO == e.kind) ? XL_CAN_MSG_FLAG_TX_COMPLETED : 0);
    std::memcpy(ev->tagData.msg.data, e.frame.data, 8);
  }
  *count = 1;
  return XL_SUCCESS;
}

FAKE_EXPORT XLstatus XL_CALL
xlCanReceive(XLportHandle port, XLcanRxEvent *ev)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  if (!g_ports.count(port) || (4 != g_ports[port].version)) {
    return XL_ERR_WRONG_PARAMETER;
  }
  Port &p = g_ports[port];
  if (p.rx.empty()) {
    return XL_ERR_QUEUE_IS_EMPTY;
  }
  const Event e = p.rx.front();
  p.rx.pop_front();
  std::memset(ev, 0, sizeof(*ev));
  ev->size = sizeof(*ev);
  if (Event::CHIP == e.kind) {
    ev->tag                             = XL_CAN_EV_TAG_CHIP_STATE;
    ev->tagData.canChipState.busStatus = e.busStatus;
  }
  else {
    ev->tag                    = (Event::TX_ECHO == e.kind) ? 0x0404 : XL_CAN_EV_TAG_RX_OK; // TX_OK
    XL_CAN_EV_RX_MSG &m        = ev->tagData.canRxOkMsg;
    m.id                       = e.frame.id;
    m.dlc                      = fakeLengthToDlc(e.frame.length);
    m.flags                    = (e.frame.rtr ? XL_CAN_RXMSG_FLAG_RTR : 0) | (e.frame.fd ? XL_CAN_RXMSG_FLAG_EDL : 0) |
              (e.frame.brs ? XL_CAN_RXMSG_FLAG_BRS : 0);
    std::memcpy(m.data, e.frame.data, 64);
  }
  return XL_SUCCESS;
}

FAKE_EXPORT XLstatus XL_CALL
xlCanRequestChipState(XLportHandle port, XLaccess mask)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  if (!g_ports.count(port) || (channelOf(mask) != g_ports[port].channel)) {
    return XL_ERR_WRONG_PARAMETER;
  }
  Event e;
  std::memset(&e, 0, sizeof(e));
  e.kind      = Event::CHIP;
  e.busStatus = g_ch[g_ports[port].channel].busStatus;
  g_ports[port].rx.push_back(e);
  return XL_SUCCESS;
}

FAKE_EXPORT char *XL_CALL
xlGetErrorString(XLstatus)
{
  static char text[] = "fake XL error";
  return text;
}

// --- For the test ---------------------------------------------------------

/// what: 0 ports, 1 on the bus, 2 bit rate, 3 FD arbitration bit rate,
/// 4 FD data bit rate, 5 output mode; channel 2: xlOpenDriver count
FAKE_EXPORT long
FakeGet(int ch, int what)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  if (2 == ch) {
    return g_driverOpens;
  }
  const Channel &c = g_ch[ch & 1];
  switch (what) {
    case 0: {
      long n = 0;
      for (auto &p : g_ports) {
        n += (p.second.channel == (ch & 1));
      }
      return n;
    }
    case 1:
      return c.active;
    case 2:
      return (long) c.bitrate;
    case 3:
      return (long) c.fdArb;
    case 4:
      return (long) c.fdData;
    case 5:
      return c.output;
    default:
      return -1;
  }
}

FAKE_EXPORT void
FakeSetBusStatus(int ch, int status)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  g_ch[ch & 1].busStatus = (uint8_t) status;
}
