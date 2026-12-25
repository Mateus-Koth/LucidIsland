#pragma once
#ifndef UNICODE
#define UNICODE
#define _UNICODE
#endif
#define _WIN32_WINNT 0x0A00
#define NTDDI_VERSION 0x0A000006
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <shlwapi.h>
#include <propsys.h>
#include <dwmapi.h>
#include <string>
#include <vector>
#include <map>
#include <memory>
#include <functional>
#include <algorithm>
#include <mutex>
#include <thread>
#include <atomic>
namespace Gdiplus { using std::min; using std::max; }
#include <gdiplus.h>
#include "glass.h"
using std::wstring; using std::vector;

template <class T> struct Com {   // ponteiro COM minimo
    T* p = nullptr;
    Com() {} ~Com() { if (p) p->Release(); }
    Com(const Com& o) : p(o.p) { if (p) p->AddRef(); }
    Com& operator=(const Com& o) { if (o.p) o.p->AddRef(); if (p) p->Release(); p = o.p; return *this; }
    T** operator&() { if (p) { p->Release(); p = nullptr; } return &p; }
    T* operator->() const { return p; } operator T*() const { return p; }
};
static const PROPERTYKEY PK_AUMID = { { 0x9F4C2855, 0x9F79, 0x4B39, { 0xA8, 0xD0, 0xE1, 0xD4, 0x2D, 0xE1, 0xD5, 0xF3 } }, 5 };

inline wstring lower(wstring s) { CharLowerBuffW(&s[0], (DWORD)s.size()); return s; }
inline bool ends(const wstring& s, const wchar_t* e) { size_t n = wcslen(e); return s.size() >= n && !_wcsicmp(s.c_str() + s.size() - n, e); }
inline wstring stem(const wstring& p) { size_t a = p.find_last_of(L"\\/"); wstring n = a == wstring::npos ? p : p.substr(a + 1); size_t d = n.rfind(L'.'); return d == wstring::npos ? n : n.substr(0, d); }
inline wstring winClass(HWND h) { wchar_t b[128] = L""; GetClassNameW(h, b, 128); return b; }
inline wstring winText(HWND h) { wchar_t b[260] = L""; GetWindowTextW(h, b, 260); return b; }
inline wstring exeOf(DWORD pid) {
    wstring r; HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (p) { wchar_t b[1024]; DWORD n = 1024; if (QueryFullProcessImageNameW(p, 0, b, &n)) r = b; CloseHandle(p); }
    return r;
}
