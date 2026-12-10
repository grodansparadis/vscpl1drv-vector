// dynlib.h
//
// Load a shared library at run time: dlopen on Linux and macOS,
// LoadLibrary on Windows. Used to load the vendor's CAN library, so the
// driver builds without the vendor's SDK.
//
// This file is part of the VSCP (https://www.vscp.org)
// SPDX-License-Identifier: MIT
// Copyright (C) 2000-2026 Ake Hedman, Grodans Paradis AB <info@grodansparadis.com>
//

#ifndef DYNLIB_H
#define DYNLIB_H

#include <string>
#include <vector>

class CDynLib {
public:
  CDynLib();
  ~CDynLib();

  CDynLib(const CDynLib &)            = delete;
  CDynLib &operator=(const CDynLib &) = delete;

  /*!
    Load the first of names that loads. A name without a folder is searched
    for the way the system does (PATH on Windows, LD_LIBRARY_PATH and the
    system folders on Linux).
    @param names Paths or file names to try, in order
    @param err Why none loaded
    @return true when one was loaded
  */
  bool load(const std::vector<std::string> &names, std::string &err);

  void unload(void);

  bool isLoaded(void) const { return nullptr != m_handle; }

  /// The name that was loaded
  const std::string &name(void) const { return m_name; }

  /// Address of a function, nullptr if the library does not have it
  void *symbol(const char *name) const;

  /// symbol() as a function pointer of type T
  template<typename T>
  bool resolve(const char *name, T &fn) const
  {
    fn = reinterpret_cast<T>(symbol(name));
    return nullptr != fn;
  }

private:
  void *m_handle;
  std::string m_name;
};

#endif
