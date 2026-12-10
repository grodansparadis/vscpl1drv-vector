// driverinfo.h
//
// What CanalGetDriverInfo returns: an XML description of the configuration
// string and the flags, so that a host such as VSCP Works can show a dialog
// for them. Format: https://grodansparadis.github.io/vscp-doc-canal/#/canalgetdriverinfo
//
// Update it when the configuration string or the flags change.
//
// This file is part of the VSCP (https://www.vscp.org)
// SPDX-License-Identifier: MIT
// Copyright (C) 2000-2026 Ake Hedman, Grodans Paradis AB <info@grodansparadis.com>
//

#ifndef DRIVERINFO_H
#define DRIVERINFO_H

// clang-format off
#define DRIVER_INFO_XML \
"<?xml version = \"1.0\" encoding = \"UTF-8\" ?>\n" \
"<config>\n" \
"  <description format=\"text\">VSCP Level I (CANAL) driver for the CAN interfaces of Vector Informatik (VN1610, VN1630, VN1640, VN5620, ...), with CAN FD. Needs the Vector XL Driver Library (vxlapi64.dll / vxlapi.dll). Windows.</description>\n" \
"  <level>1</level>\n" \
"  <blocking>yes</blocking>\n" \
"  <infourl>https://github.com/grodansparadis/vscpl1drv-vector</infourl>\n" \
"  <items>\n" \
"    <item optional=\"true\" type=\"string\" default=\"can0\" description=\"Channel: can0 - can63, the global channel index of the Vector driver (Vector Hardware Config), as Qt's vectorcan plugin (default can0).\" infourl=\"https://github.com/grodansparadis/vscpl1drv-vector/blob/master/docs/configure.md\" />\n" \
"    <item optional=\"true\" type=\"choice\" default=\"125\" description=\"Bit rate in kbit/s (default 125).\" infourl=\"https://github.com/grodansparadis/vscpl1drv-vector/blob/master/docs/configure.md\">\n" \
"      <choice value=\"10\" description=\"10 kbit/s\" />\n" \
"      <choice value=\"20\" description=\"20 kbit/s\" />\n" \
"      <choice value=\"50\" description=\"50 kbit/s\" />\n" \
"      <choice value=\"100\" description=\"100 kbit/s\" />\n" \
"      <choice value=\"125\" description=\"125 kbit/s\" />\n" \
"      <choice value=\"250\" description=\"250 kbit/s\" />\n" \
"      <choice value=\"500\" description=\"500 kbit/s\" />\n" \
"      <choice value=\"800\" description=\"800 kbit/s\" />\n" \
"      <choice value=\"1000\" description=\"1 Mbit/s\" />\n" \
"    </item>\n" \
"    <item optional=\"true\" type=\"choice\" default=\"2000\" description=\"CAN FD data bit rate in kbit/s (default 2000).\" infourl=\"https://github.com/grodansparadis/vscpl1drv-vector/blob/master/docs/configure.md\">\n" \
"      <choice value=\"1000\" description=\"1 Mbit/s\" />\n" \
"      <choice value=\"2000\" description=\"2 Mbit/s\" />\n" \
"      <choice value=\"4000\" description=\"4 Mbit/s\" />\n" \
"      <choice value=\"5000\" description=\"5 Mbit/s\" />\n" \
"      <choice value=\"8000\" description=\"8 Mbit/s\" />\n" \
"    </item>\n" \
"    <item optional=\"true\" type=\"string\" description=\"Path of the XL Driver Library (default vxlapi64.dll / vxlapi.dll).\" infourl=\"https://github.com/grodansparadis/vscpl1drv-vector/blob/master/docs/configure.md\" />\n" \
"    <item optional=\"true\" type=\"uint32\" min=\"1\" max=\"1000000\" description=\"Size of the receive queue in frames (default 1000).\" infourl=\"https://github.com/grodansparadis/vscpl1drv-vector/blob/master/docs/configure.md\" />\n" \
"  </items>\n" \
"  <flags>\n" \
"    <bit pos=\"0\" width=\"1\" type=\"bool\" description=\"Listen only: never send or acknowledge.\" infourl=\"https://github.com/grodansparadis/vscpl1drv-vector/blob/master/docs/configure.md\" />\n" \
"    <bit pos=\"1\" width=\"1\" type=\"bool\" description=\"CAN FD.\" infourl=\"https://github.com/grodansparadis/vscpl1drv-vector/blob/master/docs/configure.md\" />\n" \
"    <bit pos=\"2\" width=\"1\" type=\"bool\" description=\"Receive own sent frames.\" infourl=\"https://github.com/grodansparadis/vscpl1drv-vector/blob/master/docs/configure.md\" />\n" \
"  </flags>\n" \
"</config>\n"
// clang-format on

#endif
