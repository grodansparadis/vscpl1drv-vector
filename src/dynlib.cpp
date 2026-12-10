// dynlib.cpp
//
// Load a shared library at run time. See dynlib.h.
//
// This file is part of the VSCP (https://www.vscp.org)
// SPDX-License-Identifier: MIT
// Copyright (C) 2000-2026 Ake Hedman, Grodans Paradis AB <info@grodansparadis.com>
//

#include "dynlib.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

CDynLib::CDynLib()
  : m_handle(nullptr)
{
}

CDynLib::~CDynLib()
{
  unload();
}

bool
CDynLib::load(const std::vector<std::string> &names, std::string &err)
{
  unload();
  err.clear();
  for (const std::string &name : names) {
    if (name.empty()) {
      continue;
    }
#ifdef _WIN32
    HMODULE h = LoadLibraryA(name.c_str());
    if (nullptr != h) {
      m_handle = (void *) h;
      m_name   = name;
      return true;
    }
    err += name + ": error " + std::to_string((unsigned long) GetLastError()) + ". ";
#else
    void *h = dlopen(name.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (nullptr != h) {
      m_handle = h;
      m_name   = name;
      return true;
    }
    const char *e = dlerror();
    err += std::string((nullptr != e) ? e : name.c_str()) + ". ";
#endif
  }
  if (err.empty()) {
    err = "No library name";
  }
  return false;
}

void
CDynLib::unload(void)
{
  if (nullptr == m_handle) {
    return;
  }
#ifdef _WIN32
  FreeLibrary((HMODULE) m_handle);
#else
  dlclose(m_handle);
#endif
  m_handle = nullptr;
  m_name.clear();
}

void *
CDynLib::symbol(const char *name) const
{
  if (nullptr == m_handle) {
    return nullptr;
  }
#ifdef _WIN32
  return (void *) GetProcAddress((HMODULE) m_handle, name);
#else
  return dlsym(m_handle, name);
#endif
}
