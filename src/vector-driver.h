// vector-driver.h
//
// The driver object of the VSCP Level I (CANAL) driver for Vector
// Informatik CAN interfaces (VN1610, VN1630, VN1640, VN5620, ...).
//
// One CVectorDriver is created for every CanalOpen. It owns one CAN channel
// of the Vector driver, a worker thread that reads from it and the receive
// queue the CANAL functions take frames from. The parts marked HARDWARE in
// vector-driver.cpp use the XL Driver Library (see xl-lib.h), which is
// loaded at run time.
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

#ifndef VECTOR_DRIVER_H
#define VECTOR_DRIVER_H

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <thread>

#include <canal.h>

// Flags given to CanalOpen
#include "xl-lib.h"

#define VECTOR_FLAG_LISTEN_ONLY 0x00000001 // Only listen, never acknowledge or send
#define VECTOR_FLAG_FD          0x00000002 // Open the interface for CAN FD
#define VECTOR_FLAG_RECEIVE_OWN 0x00000004 // Sent frames are also received

/// Default bit rates in bit/s
#define VECTOR_DEFAULT_BITRATE      125000
#define VECTOR_DEFAULT_DATA_BITRATE 2000000

// Defaults for the configuration string
#define VECTOR_DEFAULT_QUEUE_SIZE 1000

class CVectorDriver {
public:
  CVectorDriver();
  ~CVectorDriver();

  /*!
    Open the interface.
    @param config CANAL configuration string (see parseConfig)
    @param flags CanalOpen flags (VECTOR_FLAG_*)
    @return CANAL_ERROR_SUCCESS or a CANAL error code
  */
  int open(const char *config, unsigned long flags);

  /*!
    Close the interface. Safe to call more than once.
  */
  void close(void);

  /*!
    Send a frame. Classic frames have sizeData <= 8 and no
    CANAL_IDFLAG_FD; FD frames need VECTOR_FLAG_FD at open.
    @param msg Frame to send
    @param timeout Milliseconds to wait for room in the transmit path,
           0 = do not wait (CanalSend), CANAL_BLOCK_FOREVER is not used here
    @return CANAL_ERROR_SUCCESS or a CANAL error code
  */
  int send(const canalMsgFD &msg, uint32_t timeout = 0);

  /*!
    Get the next received frame that passes the filter.
    @param msg Receives the frame
    @param fd true when called from the FD functions. Classic calls never
           get FD frames; they are skipped.
    @param block true to wait for a frame
    @param timeout Milliseconds to wait when blocking, 0 = forever
    @return CANAL_ERROR_SUCCESS, CANAL_ERROR_FIFO_EMPTY (not blocking) or
            CANAL_ERROR_TIMEOUT
  */
  int receive(canalMsgFD &msg, bool fd, bool block, uint32_t timeout);

  /*!
    Number of frames waiting (classic frames only when fd is false)
  */
  int dataAvailable(bool fd);

  void setFilter(uint32_t filter);
  void setMask(uint32_t mask);
  int setBaudrate(uint32_t baudrate);

  void getStatus(canalStatus &status);
  void getStatistics(canalStatistics &statistics);

  bool isOpen(void) const { return m_bOpen; }
  bool isFd(void) const { return m_flags & VECTOR_FLAG_FD; }

private:
  /*!
    Parse the CANAL configuration string "channel;bitrate;data-bitrate;
    library;queue-size", all optional (see docs/configure.md).
  */
  bool parseConfig(const char *config);

  // Put a received frame in the queue (filter, statistics, overrun)
  void addReceived(const canalMsgFD &msg);

  // Set the last error reported by CanalGetStatus
  void setError(unsigned long code, const std::string &text);

  // The worker thread reads from the hardware
  void workerThread(void);

  // --- HARDWARE: the XL Driver Library -------------------------------------
  void hwChipState(uint8_t busStatus);
  int hwConfigure(uint32_t bitrate);
  bool hwOpen(void);
  void hwClose(void);
  int hwWrite(const canalMsgFD &msg);
  bool hwRead(canalMsgFD &msg, uint32_t timeout);
  int hwSetBaudrate(uint32_t baudrate);
  // -------------------------------------------------------------------------

  // Configuration
  unsigned long m_flags;
  uint32_t m_channelIndex; // Global channel index of the Vector driver (canN)
  uint32_t m_bitrate;      // bit/s
  uint32_t m_dataBitrate;  // bit/s, CAN FD data phase
  std::string m_library;   // Path of the XL library, empty = default
  size_t m_maxQueue;    // Max frames in the receive queue

  std::atomic<bool> m_bOpen;
  std::atomic<bool> m_bRun;
  std::thread m_worker;

  // Receive queue
  std::mutex m_mutex;
  std::condition_variable m_cv;
  std::deque<canalMsgFD> m_queue;

  // Filter/mask: a frame passes when ((id ^ filter) & mask) == 0
  std::atomic<uint32_t> m_filter;
  std::atomic<uint32_t> m_mask;

  // Status and statistics (protected by m_mutex)
  canalStatistics m_stat;
  canalStatus m_status;

  std::chrono::steady_clock::time_point m_start; // Time stamp base

  // HARDWARE: the XL Driver Library (nullptr when closed)
  const xl::Api *m_api;
  xl::XLportHandle m_port;
  xl::XLaccess m_xlMask;       // 1 << m_channelIndex
  xl::XLaccess m_permission; // m_xlMask if this port may change the configuration
  std::mutex m_hwMutex;      // Calls into the library for this channel
  std::condition_variable m_hwCv;
  std::deque<canalMsgFD> m_own; // Own frames to receive (VECTOR_FLAG_RECEIVE_OWN)
  std::chrono::steady_clock::time_point m_nextStatus; // Next chip state request
  uint8_t m_busStatus;       // Last XL_CHIPSTAT_*
};

#endif
