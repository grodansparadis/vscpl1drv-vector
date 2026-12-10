// xl-lib.cpp
//
// The XL Driver Library loaded at run time. See xl-lib.h.
//
// This file is part of the VSCP (https://www.vscp.org)
// SPDX-License-Identifier: MIT
// Copyright (C) 2000-2026 Ake Hedman, Grodans Paradis AB <info@grodansparadis.com>
//

#include "xl-lib.h"

#include "dynlib.h"

#include <cstring>
#include <mutex>
#include <vector>

namespace xl {

namespace {

std::mutex g_mutex;
CDynLib g_lib;
Api g_api;
int g_users = 0;

std::vector<std::string>
defaultNames(void)
{
#if defined(_WIN32) && (defined(_WIN64) || defined(__x86_64__))
  return { "vxlapi64.dll" };
#elif defined(_WIN32)
  return { "vxlapi.dll" };
#else
  return { "libvxlapi.so" }; // Vector has no such library; a path must be given
#endif
}

bool
resolveAll(std::string &err)
{
  bool ok = true;
#define XL_RESOLVE(f)                                                                                                  \
  if (!g_lib.resolve(#f, g_api.f)) {                                                                                   \
    err += std::string(#f) + " ";                                                                                      \
    ok = false;                                                                                                        \
  }
  XL_RESOLVE(xlOpenDriver)
  XL_RESOLVE(xlCloseDriver)
  XL_RESOLVE(xlOpenPort)
  XL_RESOLVE(xlClosePort)
  XL_RESOLVE(xlActivateChannel)
  XL_RESOLVE(xlDeactivateChannel)
  XL_RESOLVE(xlCanSetChannelBitrate)
  XL_RESOLVE(xlCanTransmit)
  XL_RESOLVE(xlReceive)
  XL_RESOLVE(xlCanRequestChipState)
  XL_RESOLVE(xlGetErrorString)
#undef XL_RESOLVE
  g_lib.resolve("xlCanSetChannelOutput", g_api.xlCanSetChannelOutput);
  g_lib.resolve("xlCanFdSetConfiguration", g_api.xlCanFdSetConfiguration);
  g_lib.resolve("xlCanReceive", g_api.xlCanReceive);
  g_lib.resolve("xlCanTransmitEx", g_api.xlCanTransmitEx);
  if (!ok) {
    err = "The XL library " + g_lib.name() + " does not have: " + err;
  }
  return ok;
}

} // namespace

const Api *
acquire(const std::string &path, std::string &err)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  if (0 == g_users) {
    std::vector<std::string> names = path.empty() ? defaultNames() : std::vector<std::string>{ path };
    if (!g_lib.load(names, err)) {
      err = "Unable to load the Vector XL library: " + err;
      return nullptr;
    }
    if (!resolveAll(err)) {
      g_lib.unload();
      return nullptr;
    }
    const XLstatus rv = g_api.xlOpenDriver();
    if (XL_SUCCESS != rv) {
      err = "Vector xlOpenDriver: error " + std::to_string(rv) + " (is the Vector driver installed?)";
      g_lib.unload();
      return nullptr;
    }
  }
  g_users++;
  return &g_api;
}

void
release(void)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  if ((g_users > 0) && (0 == --g_users)) {
    g_api.xlCloseDriver();
    g_lib.unload();
  }
}

std::string
errorText(XLstatus status)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  if ((g_users > 0) && (nullptr != g_api.xlGetErrorString)) {
    const char *text = g_api.xlGetErrorString(status);
    if ((nullptr != text) && text[0]) {
      return std::string(text) + " (" + std::to_string(status) + ")";
    }
  }
  return "XL error " + std::to_string(status);
}

XLcanFdConf
fdConf(uint32_t arbitrationBitRate, uint32_t dataBitRate)
{
  XLcanFdConf conf;
  std::memset(&conf, 0, sizeof(conf));
  if ((arbitrationBitRate < 5000) || (dataBitRate < arbitrationBitRate)) {
    return conf;
  }

  int prescaler = 1;
  switch (arbitrationBitRate) {
    case 5000: prescaler = 50; break;
    case 10000: prescaler = 25; break;
    case 20000: prescaler = 20; break;
    case 33333: prescaler = 8; break;
    case 50000: prescaler = 5; break;
    case 83333: prescaler = 3; break;
    case 100000: prescaler = 4; break;
    case 125000: prescaler = 2; break;
    default: break;
  }
  const int clock         = 80000000;
  double samplePoint      = 0.75;
  conf.arbitrationBitRate = arbitrationBitRate;
  const int cyclesAbr     = clock / (int) arbitrationBitRate / prescaler;
  conf.tseg1Abr           = (uint32_t) (cyclesAbr * samplePoint) - 1;
  conf.tseg2Abr           = (uint32_t) (cyclesAbr * (1 - samplePoint));
  conf.sjwAbr             = conf.tseg2Abr;

  prescaler = 1;
  switch (dataBitRate) {
    case 25000: prescaler = 20; break;
    case 50000: prescaler = 10; break;
    case 83333: prescaler = 6; break;
    case 100000: prescaler = 5; break;
    case 125000: prescaler = 4; break;
    case 250000: prescaler = 2; break;
    case 8000000: samplePoint = 0.70; break;
    default: break;
  }
  conf.dataBitRate    = dataBitRate;
  const int cyclesDbr = clock / (int) dataBitRate / prescaler;
  conf.tseg1Dbr       = (uint32_t) (cyclesDbr * samplePoint) - 1;
  conf.tseg2Dbr       = (uint32_t) (cyclesDbr * (1 - samplePoint));
  conf.sjwDbr         = conf.tseg2Dbr;
  return conf;
}

uint8_t
dlcToLength(uint8_t dlc)
{
  static const uint8_t lengths[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 12, 16, 20, 24, 32, 48, 64 };
  return lengths[dlc & 0x0f];
}

uint8_t
lengthToDlc(uint8_t length)
{
  for (uint8_t dlc = 0; dlc < 16; dlc++) {
    if (dlcToLength(dlc) >= length) {
      return dlc;
    }
  }
  return 15;
}

} // namespace xl
