// vector-driver.cpp
//
// The driver object of the VSCP Level I (CANAL) driver for Vector
// Informatik CAN interfaces.
// See vector-driver.h.
//
// This file is part of the VSCP (https://www.vscp.org)
//
// The MIT License (MIT)
//
// Copyright (C) 2000-2026 Ake Hedman, Grodans Paradis AB <info@grodansparadis.com>
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.
//

#include "vector-driver.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <vector>

///////////////////////////////////////////////////////////////////////////////
// Helpers
//

// Split "a;b;c" into its parts (empty parts kept)
static std::vector<std::string>
splitConfig(const std::string &str)
{
  std::vector<std::string> parts;
  std::string part;
  std::istringstream in(str);
  while (std::getline(in, part, ';')) {
    // Trim white space
    size_t b = part.find_first_not_of(" \t\r\n");
    size_t e = part.find_last_not_of(" \t\r\n");
    parts.push_back((std::string::npos == b) ? std::string() : part.substr(b, e - b + 1));
  }
  return parts;
}

// Parse a decimal or 0x hex number. Empty gives the default.
static bool
parseNumber(const std::string &str, uint32_t def, uint32_t max, uint32_t &value)
{
  if (str.empty()) {
    value = def;
    return true;
  }
  char *end              = nullptr;
  unsigned long long val = std::strtoull(str.c_str(), &end, 0); // 0x.. = hex
  if ((nullptr == end) || ('\0' != *end) || (val > max)) {
    return false;
  }
  value = (uint32_t) val;
  return true;
}

///////////////////////////////////////////////////////////////////////////////
// CVectorDriver
//

CVectorDriver::CVectorDriver()
  : m_flags(0)
  , m_channelIndex(0)
  , m_bitrate(VECTOR_DEFAULT_BITRATE)
  , m_dataBitrate(VECTOR_DEFAULT_DATA_BITRATE)
  , m_maxQueue(VECTOR_DEFAULT_QUEUE_SIZE)
  , m_bOpen(false)
  , m_bRun(false)
  , m_filter(0)
  , m_mask(0)
  , m_api(nullptr)
  , m_port(xl::XL_INVALID_PORTHANDLE)
  , m_xlMask(0)
  , m_permission(0)
  , m_busStatus(0)
{
  std::memset(&m_stat, 0, sizeof(m_stat));
  std::memset(&m_status, 0, sizeof(m_status));
}

CVectorDriver::~CVectorDriver()
{
  close();
}

/*!
  A bit rate as bit/s: a CANAL_BAUD_* code (1-9), kbit/s (10-1000) or bit/s.
  0 if it is not 5 kbit/s - 1 Mbit/s.
*/
static uint32_t
toBitrate(uint32_t value)
{
  static const uint32_t canalCodes[] = { 0, 1000, 800, 500, 250, 125, 100, 50, 20, 10 };
  if ((value >= CANAL_BAUD_1000) && (value <= CANAL_BAUD_10)) {
    return canalCodes[value] * 1000;
  }
  const uint32_t bps = (value <= 1000) ? value * 1000 : value;
  return ((bps >= 5000) && (bps <= 1000000)) ? bps : 0;
}

/// A CAN FD data bit rate as bit/s (kbit/s up to 12000, or bit/s), 0 if out of range
static uint32_t
toDataBitrate(uint32_t value)
{
  const uint32_t bps = (value <= 12000) ? value * 1000 : value;
  return ((bps >= 5000) && (bps <= 12000000)) ? bps : 0;
}

bool
CVectorDriver::parseConfig(const char *config)
{
  std::vector<std::string> parts = splitConfig((nullptr == config) ? "" : config);
  parts.resize(5); // Missing parts are empty, i.e. defaults

  // Channel: canN (the names of Qt's vectorcan plugin) or N
  std::string channel = parts[0];
  for (char &c : channel) {
    c = (char) std::tolower((unsigned char) c);
  }
  if ((channel.size() > 3) && (0 == channel.compare(0, 3, "can"))) {
    channel = channel.substr(3);
  }
  if (!parseNumber(channel, 0, 63, m_channelIndex)) {
    setError(CANAL_ERROR_PARAMETER, "Invalid channel, can0 - can63 (part 1 of the configuration)");
    return false;
  }

  uint32_t bitrate, dataBitrate;
  if (!parseNumber(parts[1], VECTOR_DEFAULT_BITRATE, 0xffffffff, bitrate) || (0 == toBitrate(bitrate))) {
    setError(CANAL_ERROR_PARAMETER, "Invalid bit rate, 5 - 1000 kbit/s (part 2 of the configuration)");
    return false;
  }
  m_bitrate = toBitrate(bitrate);
  if (!parseNumber(parts[2], VECTOR_DEFAULT_DATA_BITRATE, 0xffffffff, dataBitrate) ||
      (0 == toDataBitrate(dataBitrate)) || (toDataBitrate(dataBitrate) < m_bitrate)) {
    setError(CANAL_ERROR_PARAMETER,
             "Invalid CAN FD data bit rate, the bit rate - 12000 kbit/s (part 3 of the configuration)");
    return false;
  }
  m_dataBitrate = toDataBitrate(dataBitrate);

  m_library = parts[3];

  uint32_t queue;
  if (!parseNumber(parts[4], VECTOR_DEFAULT_QUEUE_SIZE, 1000000, queue) || (0 == queue)) {
    setError(CANAL_ERROR_PARAMETER, "Invalid receive queue size (part 5 of the configuration)");
    return false;
  }
  m_maxQueue = queue;
  return true;
}

int
CVectorDriver::open(const char *config, unsigned long flags)
{
  if (m_bOpen) {
    return CANAL_ERROR_INIT_READY;
  }

  m_flags = flags;
  if (!parseConfig(config)) {
    return CANAL_ERROR_PARAMETER;
  }

  m_start = std::chrono::steady_clock::now();
  if (!hwOpen()) {
    return CANAL_ERROR_HARDWARE; // hwOpen() set the error
  }

  m_bRun   = true;
  m_worker = std::thread(&CVectorDriver::workerThread, this);
  m_bOpen  = true;

  std::lock_guard<std::mutex> lock(m_mutex);
  m_status.channel_status = CANAL_STATUS_ACTIVE;
  return CANAL_ERROR_SUCCESS;
}

void
CVectorDriver::close(void)
{
  if (!m_bRun && !m_worker.joinable()) {
    return;
  }

  m_bRun = false;
  m_hwCv.notify_all();
  if (m_worker.joinable()) {
    m_worker.join();
  }
  hwClose();
  m_bOpen = false;

  // Wake blocking receivers so they can return
  {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_status.channel_status = CANAL_STATUS_STOPPED;
  }
  m_cv.notify_all();
}

int
CVectorDriver::send(const canalMsgFD &msg, uint32_t /*timeout*/)
{
  if (!m_bOpen) {
    return CANAL_ERROR_NOT_OPEN;
  }

  const bool fdFrame = (msg.flags & CANAL_IDFLAG_FD);
  if (fdFrame && !isFd()) {
    return CANAL_ERROR_FD_SUPPORT;
  }
  if (fdFrame) {
    // CAN FD has these lengths only
    static const uint8_t fdSizes[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 12, 16, 20, 24, 32, 48, 64 };
    bool ok = false;
    for (uint8_t n : fdSizes) {
      ok = ok || (n == msg.sizeData);
    }
    if (!ok) {
      return CANAL_ERROR_MTU;
    }
  }
  else if (msg.sizeData > 8) {
    return CANAL_ERROR_MTU;
  }
  const uint32_t maxId = (msg.flags & CANAL_IDFLAG_EXTENDED) ? CAN_MAX_EXTENDED_ID : CAN_MAX_STANDARD_ID;
  if (msg.id > maxId) {
    return CANAL_ERROR_CAN_ID;
  }

  int rv = hwWrite(msg);
  if (CANAL_ERROR_SUCCESS == rv) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_stat.cntTransmitFrames++;
    m_stat.cntTransmitData += msg.sizeData;
  }
  return rv;
}

void
CVectorDriver::addReceived(const canalMsgFD &msgIn)
{
  canalMsgFD msg = msgIn;

  // The filter is applied to the id. A mask bit set to one means that
  // bit must be equal to the filter bit. Mask 0 lets everything through.
  if ((msg.id ^ m_filter) & m_mask) {
    return;
  }

  // Time stamp in microseconds (wraps after ~71 minutes, as in CANAL)
  msg.timestamp = (uint32_t) std::chrono::duration_cast<std::chrono::microseconds>(
                    std::chrono::steady_clock::now() - m_start)
                    .count();

  {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_queue.size() >= m_maxQueue) {
      m_stat.cntOverruns++;
      m_status.channel_status |= CANAL_STATUS_RECIVE_BUFFER_FULL;
      return;
    }
    m_status.channel_status &= ~CANAL_STATUS_RECIVE_BUFFER_FULL;
    m_queue.push_back(msg);
    m_stat.cntReceiveFrames++;
    m_stat.cntReceiveData += msg.sizeData;
  }
  m_cv.notify_one();
}

int
CVectorDriver::receive(canalMsgFD &msg, bool fd, bool block, uint32_t timeout)
{
  std::unique_lock<std::mutex> lock(m_mutex);

  // Classic callers do not get FD frames: drop them from the head
  auto dropFd = [&]() {
    if (!fd) {
      while (!m_queue.empty() && (m_queue.front().flags & CANAL_IDFLAG_FD)) {
        m_queue.pop_front();
      }
    }
  };

  dropFd();
  if (m_queue.empty()) {
    if (!block) {
      return m_bOpen ? CANAL_ERROR_FIFO_EMPTY : CANAL_ERROR_NOT_OPEN;
    }
    auto ready = [&]() {
      dropFd();
      return !m_queue.empty() || !m_bOpen;
    };
    if (CANAL_BLOCK_FOREVER == timeout) {
      m_cv.wait(lock, ready);
    }
    else if (!m_cv.wait_for(lock, std::chrono::milliseconds(timeout), ready)) {
      return CANAL_ERROR_TIMEOUT;
    }
    if (m_queue.empty()) {
      return CANAL_ERROR_NOT_OPEN; // Closed while waiting
    }
  }

  msg = m_queue.front();
  m_queue.pop_front();
  return CANAL_ERROR_SUCCESS;
}

int
CVectorDriver::dataAvailable(bool fd)
{
  std::lock_guard<std::mutex> lock(m_mutex);
  if (fd) {
    return (int) m_queue.size();
  }
  int count = 0;
  for (const auto &m : m_queue) {
    if (!(m.flags & CANAL_IDFLAG_FD)) {
      count++;
    }
  }
  return count;
}

void
CVectorDriver::setFilter(uint32_t filter)
{
  m_filter = filter;
}

void
CVectorDriver::setMask(uint32_t mask)
{
  m_mask = mask;
}

int
CVectorDriver::setBaudrate(uint32_t baudrate)
{
  if (!m_bOpen) {
    return CANAL_ERROR_NOT_OPEN;
  }
  return hwSetBaudrate(baudrate);
}

void
CVectorDriver::getStatus(canalStatus &status)
{
  std::lock_guard<std::mutex> lock(m_mutex);
  status = m_status;
}

void
CVectorDriver::getStatistics(canalStatistics &statistics)
{
  std::lock_guard<std::mutex> lock(m_mutex);
  statistics = m_stat;
}

void
CVectorDriver::setError(unsigned long code, const std::string &text)
{
  std::lock_guard<std::mutex> lock(m_mutex);
  m_status.lasterrorcode    = code;
  m_status.lasterrorsubcode = 0;
  std::strncpy(m_status.lasterrorstr, text.c_str(), sizeof(m_status.lasterrorstr) - 1);
  m_status.lasterrorstr[sizeof(m_status.lasterrorstr) - 1] = '\0';
}

void
CVectorDriver::workerThread(void)
{
  canalMsgFD msg;
  while (m_bRun) {
    std::memset(&msg, 0, sizeof(msg));
    if (hwRead(msg, 100)) {
      addReceived(msg);
    }
  }
}

///////////////////////////////////////////////////////////////////////////////
//                                HARDWARE
//
// A CAN channel of the Vector driver through the XL Driver Library, which is
// loaded at run time (xl-lib.cpp). A classic channel uses the XLevent
// functions (interface version 3), a CAN FD channel the XLcanRxEvent /
// XLcanTxEvent functions (version 4). hwRead() polls the port's receive
// queue; the bus state comes as chip state events, asked for four times a
// second.
///////////////////////////////////////////////////////////////////////////////

/*!
  Set the bit rate(s) and the output mode, when this port has init access
  (m_permission). Called with the channel off the bus.
*/
int
CVectorDriver::hwConfigure(uint32_t bitrate)
{
  if (0 == m_permission) {
    return CANAL_ERROR_SUCCESS; // Another program configures the channel
  }
  xl::XLstatus rv;
  if (isFd()) {
    xl::XLcanFdConf conf = xl::fdConf(bitrate, m_dataBitrate);
    if (0 == conf.arbitrationBitRate) {
      return CANAL_ERROR_BAUDRATE;
    }
    rv = m_api->xlCanFdSetConfiguration(m_port, m_xlMask, &conf);
  }
  else {
    rv = m_api->xlCanSetChannelBitrate(m_port, m_xlMask, bitrate);
  }
  if (xl::XL_SUCCESS != rv) {
    setError(CANAL_ERROR_BAUDRATE, "Unable to set the bit rate: " + xl::errorText(rv));
    return CANAL_ERROR_BAUDRATE;
  }

  // The output mode stays set in the interface, so set it every time
  const bool listenOnly = (0 != (m_flags & VECTOR_FLAG_LISTEN_ONLY));
  if (nullptr != m_api->xlCanSetChannelOutput) {
    rv = m_api->xlCanSetChannelOutput(m_port, m_xlMask,
                                      listenOnly ? xl::XL_OUTPUT_MODE_SILENT : xl::XL_OUTPUT_MODE_NORMAL);
    if ((xl::XL_SUCCESS != rv) && listenOnly) {
      setError(CANAL_ERROR_NOT_SUPPORTED, "Unable to listen only: " + xl::errorText(rv));
      return CANAL_ERROR_NOT_SUPPORTED;
    }
  }
  else if (listenOnly) {
    setError(CANAL_ERROR_NOT_SUPPORTED, "Unable to listen only: the XL library has no xlCanSetChannelOutput");
    return CANAL_ERROR_NOT_SUPPORTED;
  }
  return CANAL_ERROR_SUCCESS;
}

bool
CVectorDriver::hwOpen(void)
{
  std::string err;
  const xl::Api *api = xl::acquire(m_library, err);
  if (nullptr == api) {
    setError(CANAL_ERROR_LIBRARY, err);
    return false;
  }
  if (isFd() &&
      ((nullptr == api->xlCanFdSetConfiguration) || (nullptr == api->xlCanReceive) || (nullptr == api->xlCanTransmitEx))) {
    setError(CANAL_ERROR_FD_SUPPORT, "The XL library has no CAN FD functions");
    xl::release();
    return false;
  }

  xl::XLaccess mask       = ((xl::XLaccess) 1) << m_channelIndex;
  xl::XLaccess permission = mask; // Ask for init access
  xl::XLportHandle port   = xl::XL_INVALID_PORTHANDLE;
  char appName[]          = "VSCP";
  xl::XLstatus rv         = api->xlOpenPort(&port, appName, mask, &permission, isFd() ? 8192 : 1024,
                                    isFd() ? xl::XL_INTERFACE_VERSION_V4 : xl::XL_INTERFACE_VERSION,
                                    xl::XL_BUS_TYPE_CAN);
  if ((xl::XL_SUCCESS != rv) || (xl::XL_INVALID_PORTHANDLE == port)) {
    setError(CANAL_ERROR_HARDWARE,
             "Unable to open Vector channel can" + std::to_string(m_channelIndex) + ": " + xl::errorText(rv));
    xl::release();
    return false;
  }

  {
    std::lock_guard<std::mutex> lock(m_hwMutex);
    m_api        = api;
    m_port       = port;
    m_xlMask       = mask;
    m_permission = permission & mask;
    m_busStatus  = 0;
    m_own.clear();
    m_nextStatus = std::chrono::steady_clock::now();
  }

  int crv = hwConfigure(m_bitrate);
  if (CANAL_ERROR_SUCCESS == crv) {
    rv = api->xlActivateChannel(port, mask, xl::XL_BUS_TYPE_CAN, xl::XL_ACTIVATE_RESET_CLOCK);
    if (xl::XL_SUCCESS != rv) {
      setError(CANAL_ERROR_HARDWARE, "Unable to go on the bus: " + xl::errorText(rv));
      crv = CANAL_ERROR_HARDWARE;
    }
  }
  if (CANAL_ERROR_SUCCESS != crv) {
    std::lock_guard<std::mutex> lock(m_hwMutex);
    api->xlClosePort(port);
    m_api  = nullptr;
    m_port = xl::XL_INVALID_PORTHANDLE;
    xl::release();
    return false;
  }
  return true;
}

void
CVectorDriver::hwClose(void)
{
  const xl::Api *api;
  {
    std::lock_guard<std::mutex> lock(m_hwMutex);
    api   = m_api;
    m_api = nullptr;
  }
  if (nullptr == api) {
    return;
  }
  api->xlDeactivateChannel(m_port, m_xlMask);
  api->xlClosePort(m_port);
  m_port = xl::XL_INVALID_PORTHANDLE;
  xl::release();
}

int
CVectorDriver::hwWrite(const canalMsgFD &msg)
{
  if (m_flags & VECTOR_FLAG_LISTEN_ONLY) {
    return CANAL_ERROR_NOT_SUPPORTED;
  }

  std::lock_guard<std::mutex> lock(m_hwMutex);
  if (nullptr == m_api) {
    return CANAL_ERROR_NOT_OPEN;
  }

  const uint32_t id = msg.id | ((msg.flags & CANAL_IDFLAG_EXTENDED) ? xl::XL_CAN_EXT_MSG_ID : 0);
  xl::XLstatus rv;
  if (isFd()) {
    xl::XLcanTxEvent ev;
    std::memset(&ev, 0, sizeof(ev));
    ev.tag                 = xl::XL_CAN_EV_TAG_TX_MSG;
    xl::XL_CAN_TX_MSG &tx = ev.tagData.canMsg;
    tx.id                  = id;
    tx.dlc                 = xl::lengthToDlc(msg.sizeData);
    if (msg.flags & CANAL_IDFLAG_FD) {
      tx.flags |= xl::XL_CAN_TXMSG_FLAG_EDL;
      if (msg.flags & CANAL_IDFLAG_BRS) {
        tx.flags |= xl::XL_CAN_TXMSG_FLAG_BRS;
      }
    }
    if (msg.flags & CANAL_IDFLAG_RTR) {
      tx.flags |= xl::XL_CAN_TXMSG_FLAG_RTR;
    }
    else {
      std::memcpy(tx.data, msg.data, msg.sizeData);
    }
    uint32_t sent = 0;
    rv            = m_api->xlCanTransmitEx(m_port, m_xlMask, 1, &sent, &ev);
    if ((xl::XL_SUCCESS == rv) && (0 == sent)) {
      rv = xl::XL_ERR_QUEUE_IS_FULL;
    }
  }
  else {
    xl::XLevent ev;
    std::memset(&ev, 0, sizeof(ev));
    ev.tag                = xl::XL_TRANSMIT_MSG;
    xl::s_xl_can_msg &tx = ev.tagData.msg;
    tx.id                 = id;
    tx.dlc                = msg.sizeData;
    if (msg.flags & CANAL_IDFLAG_RTR) {
      tx.flags |= xl::XL_CAN_MSG_FLAG_REMOTE_FRAME;
    }
    else {
      std::memcpy(tx.data, msg.data, msg.sizeData);
    }
    uint32_t count = 1;
    rv             = m_api->xlCanTransmit(m_port, m_xlMask, &count, &ev);
  }

  if (xl::XL_ERR_QUEUE_IS_FULL == rv) {
    return CANAL_ERROR_TRM_FULL;
  }
  if (xl::XL_SUCCESS != rv) {
    return CANAL_ERROR_HARDWARE;
  }
  if ((m_flags & VECTOR_FLAG_RECEIVE_OWN) && (m_own.size() < m_maxQueue)) {
    m_own.push_back(msg);
  }
  return CANAL_ERROR_SUCCESS;
}

// A chip state event. Called with m_hwMutex held.
void
CVectorDriver::hwChipState(uint8_t busStatus)
{
  unsigned long bus = CANAL_STATUS_ACTIVE;
  if (busStatus & xl::XL_CHIPSTAT_BUSOFF) {
    bus = CANAL_STATUS_BUS_OFF;
  }
  else if (busStatus & xl::XL_CHIPSTAT_ERROR_PASSIVE) {
    bus = CANAL_STATUS_PASSIVE;
  }
  else if (busStatus & xl::XL_CHIPSTAT_ERROR_WARNING) {
    bus = CANAL_STATUS_BUS_WARN;
  }
  const uint8_t added = busStatus & ~m_busStatus;
  m_busStatus         = busStatus;

  std::lock_guard<std::mutex> lock(m_mutex);
  const unsigned long keep = CANAL_STATUS_RECIVE_BUFFER_FULL | CANAL_STATUS_TRANSMIT_BUFFER_FULL;
  m_status.channel_status  = (m_status.channel_status & keep) | bus;
  if (added & xl::XL_CHIPSTAT_ERROR_WARNING) {
    m_stat.cntBusWarnings++;
  }
  if (added & xl::XL_CHIPSTAT_BUSOFF) {
    m_stat.cntBusOff++;
  }
}

bool
CVectorDriver::hwRead(canalMsgFD &msg, uint32_t timeout)
{
  const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout);

  while (m_bRun) {
    {
      std::lock_guard<std::mutex> lock(m_hwMutex);
      if (nullptr == m_api) {
        return false;
      }
      if (!m_own.empty()) {
        msg = m_own.front();
        m_own.pop_front();
        return true;
      }

      const auto now = std::chrono::steady_clock::now();
      if (now >= m_nextStatus) {
        m_nextStatus = now + std::chrono::milliseconds(250);
        m_api->xlCanRequestChipState(m_port, m_xlMask); // Answered with a chip state event
      }

      for (;;) {
        if (isFd()) {
          xl::XLcanRxEvent ev;
          std::memset(&ev, 0, sizeof(ev));
          if (xl::XL_SUCCESS != m_api->xlCanReceive(m_port, &ev)) {
            break; // XL_ERR_QUEUE_IS_EMPTY or an error: wait
          }
          if (xl::XL_CAN_EV_TAG_CHIP_STATE == ev.tag) {
            hwChipState(ev.tagData.canChipState.busStatus);
            continue;
          }
          if (xl::XL_CAN_EV_TAG_RX_OK != ev.tag) {
            continue; // Own frames (TX_OK), errors, ...
          }
          const xl::XL_CAN_EV_RX_MSG &rx = ev.tagData.canRxOkMsg;
          if (rx.flags & xl::XL_CAN_RXMSG_FLAG_EF) {
            continue;
          }
          msg.flags = 0;
          if (rx.id & xl::XL_CAN_EXT_MSG_ID) {
            msg.flags |= CANAL_IDFLAG_EXTENDED;
          }
          if (rx.flags & xl::XL_CAN_RXMSG_FLAG_RTR) {
            msg.flags |= CANAL_IDFLAG_RTR;
          }
          uint8_t length = xl::dlcToLength(rx.dlc);
          if (rx.flags & xl::XL_CAN_RXMSG_FLAG_EDL) {
            msg.flags |= CANAL_IDFLAG_FD;
            if (rx.flags & xl::XL_CAN_RXMSG_FLAG_BRS) {
              msg.flags |= CANAL_IDFLAG_BRS;
            }
            if (rx.flags & xl::XL_CAN_RXMSG_FLAG_ESI) {
              msg.flags |= CANAL_IDFLAG_ESI;
            }
          }
          else if (length > 8) {
            length = 8;
          }
          msg.id       = rx.id & ((msg.flags & CANAL_IDFLAG_EXTENDED) ? CAN_MAX_EXTENDED_ID : CAN_MAX_STANDARD_ID);
          msg.sizeData = length;
          if (!(msg.flags & CANAL_IDFLAG_RTR)) {
            std::memcpy(msg.data, rx.data, length);
          }
          return true;
        }

        xl::XLevent ev;
        std::memset(&ev, 0, sizeof(ev));
        uint32_t count = 1;
        if ((xl::XL_SUCCESS != m_api->xlReceive(m_port, &count, &ev)) || (0 == count)) {
          break; // XL_ERR_QUEUE_IS_EMPTY or an error: wait
        }
        if (xl::XL_CHIP_STATE == ev.tag) {
          hwChipState(ev.tagData.chipState.busStatus);
          continue;
        }
        if (xl::XL_RECEIVE_MSG != ev.tag) {
          continue;
        }
        const xl::s_xl_can_msg &rx = ev.tagData.msg;
        if (rx.flags & xl::XL_CAN_MSG_FLAG_OVERRUN) {
          std::lock_guard<std::mutex> slock(m_mutex);
          m_stat.cntOverruns++;
        }
        if (rx.flags & (xl::XL_CAN_MSG_FLAG_TX_COMPLETED | xl::XL_CAN_MSG_FLAG_TX_REQUEST |
                        xl::XL_CAN_MSG_FLAG_ERROR_FRAME)) {
          continue; // Own frames come from m_own; error frames are not frames
        }
        msg.flags = 0;
        if (rx.id & xl::XL_CAN_EXT_MSG_ID) {
          msg.flags |= CANAL_IDFLAG_EXTENDED;
        }
        if (rx.flags & xl::XL_CAN_MSG_FLAG_REMOTE_FRAME) {
          msg.flags |= CANAL_IDFLAG_RTR;
        }
        msg.id       = rx.id & ((msg.flags & CANAL_IDFLAG_EXTENDED) ? CAN_MAX_EXTENDED_ID : CAN_MAX_STANDARD_ID);
        msg.sizeData = (rx.dlc > 8) ? 8 : (uint8_t) rx.dlc;
        if (!(msg.flags & CANAL_IDFLAG_RTR)) {
          std::memcpy(msg.data, rx.data, msg.sizeData);
        }
        return true;
      }
    }

    // Nothing there: wait a little (close() wakes us)
    const auto now = std::chrono::steady_clock::now();
    if (now >= end) {
      return false;
    }
    std::unique_lock<std::mutex> lock(m_hwMutex);
    const auto wake = std::min(end, now + std::chrono::milliseconds(2));
    m_hwCv.wait_until(lock, wake, [&]() { return !m_bRun; });
  }
  return false;
}

int
CVectorDriver::hwSetBaudrate(uint32_t baudrate)
{
  const uint32_t bps = toBitrate(baudrate);
  if ((0 == bps) || (isFd() && (bps > m_dataBitrate))) {
    return CANAL_ERROR_BAUDRATE;
  }

  std::lock_guard<std::mutex> lock(m_hwMutex);
  if (nullptr == m_api) {
    return CANAL_ERROR_NOT_OPEN;
  }
  if (0 == m_permission) {
    return CANAL_ERROR_NOT_SUPPORTED; // No init access: another program configures the channel
  }

  // Off the bus, configure, on the bus again
  m_api->xlDeactivateChannel(m_port, m_xlMask);
  int rv = hwConfigure(bps);
  if (CANAL_ERROR_SUCCESS != rv) {
    hwConfigure(m_bitrate); // Back to the old bit rate
  }
  else {
    m_bitrate = bps;
  }
  m_api->xlActivateChannel(m_port, m_xlMask, xl::XL_BUS_TYPE_CAN, xl::XL_ACTIVATE_RESET_CLOCK);
  return rv;
}
