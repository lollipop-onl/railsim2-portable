#pragma once

// RailSim2 portable compile-firewall stub for Win32/DirectX headers.
// Provides enough surface for header parsing and object-only native builds.

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstdarg>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>
#include <list>
#include <map>
#include <set>
#include <cctype>
#include <algorithm>
#include <type_traits>

// Win32 min/max macros break libstdc++ <limits> (`numeric_limits::min()`), so
// portable builds always compile with NOMINMAX and never define them here.
#ifndef NOMINMAX
#define NOMINMAX
#endif

// These stand in for the windef.h min/max that NOMINMAX suppresses, and they
// are deliberately templates rather than macros. Do not remove them.
//
// Not redundant with std::min / std::max: the game calls them on mixed types
// (CHeightField::GetHeight clamps with min(int, max(int, float))), which
// std::min rejects because it deduces one parameter type from both arguments.
// MSVC's macros expanded to a conditional operator, so common_type<A, B>
// reproduces both the value and the result type the game was written against.
//
// Do not "fix" the comparison direction to match std::min, which tests b < a.
// These test a < b (and max tests a > b) because that is the order the windef.h
// macros used, and the order is observable once a comparison is unordered:
// MSVC's min(NaN, x) yields x, std::min(NaN, x) yields NaN. Matching the macros
// is the point here, and only mixed-type calls reach these overloads, so the
// divergence from std::min is confined to the calls the macros used to serve.
//
// Not restorable as macros either, which is why NOMINMAX stays: windows.h
// includes standard headers above, libstdc++'s bits/c++config.h has already
// run its own `#undef min` / `#undef max` by then, and a TU reaching <limits>
// afterwards parses numeric_limits::min() as a function-like macro invocation.
// That is what commit 59c3b3e removed the macros for; putting them back here
// measures as 149 of the 152 game TUs failing on Linux while macOS / libc++
// stays green, so one host alone will not show the breakage.
template <class A, class B>
constexpr typename std::common_type<A, B>::type min(const A& a, const B& b) {
  typedef typename std::common_type<A, B>::type R;
  return static_cast<R>(a) < static_cast<R>(b) ? static_cast<R>(a) : static_cast<R>(b);
}

template <class A, class B>
constexpr typename std::common_type<A, B>::type max(const A& a, const B& b) {
  typedef typename std::common_type<A, B>::type R;
  return static_cast<R>(a) > static_cast<R>(b) ? static_cast<R>(a) : static_cast<R>(b);
}

typedef int BOOL;
typedef unsigned char BYTE;
typedef unsigned short WORD;
typedef unsigned long DWORD;
typedef long LONG;
typedef unsigned long ULONG;
typedef long long LONGLONG;
typedef unsigned long long ULONGLONG;
typedef float FLOAT;
typedef double DOUBLE;
typedef int INT;
typedef unsigned int UINT;
typedef long long INT64;
typedef void* HANDLE;
typedef void* HINSTANCE;
typedef void* HWND;
typedef void* HDC;
typedef void* HBITMAP;
typedef void* HFONT;
typedef void* HIMC;
typedef void* HMMIO;
typedef void* HICON;
typedef void* HCURSOR;
typedef void* HMENU;
typedef void* HGDIOBJ;
typedef void* LPVOID;
typedef const void* LPCVOID;
typedef char* LPSTR;
typedef const char* LPCSTR;
typedef const char* LPCTSTR;
typedef wchar_t* LPWSTR;
typedef const wchar_t* LPCWSTR;
typedef BYTE* LPBYTE;
typedef DWORD* LPDWORD;
typedef DWORD* PDWORD;
typedef LONG* LPLONG;
typedef unsigned long long ULONG_PTR;
typedef long LONG_PTR;
typedef ULONG_PTR DWORD_PTR;
typedef ULONG_PTR SIZE_T;
typedef ULONG_PTR UINT_PTR;
typedef ULONG_PTR WPARAM;
typedef LONG_PTR LPARAM;
typedef LONG_PTR LRESULT;
typedef WORD ATOM;

#ifndef __int3264
#define __int3264 1
#endif

typedef void** LPDWORD_PTR;

typedef char TCHAR;
typedef char CHAR;
// wchar_t, not a 16-bit integer to match Windows' width: lib/comm.cpp hands a
// WCHAR buffer to libc's mbstowcs and L"" keys to a const WCHAR* parameter,
// both of which need WCHAR to be the same type as wchar_t, as winnt.h makes it.
// No tracked source takes sizeof(WCHAR) or stores one on disk.
typedef wchar_t WCHAR;
typedef void VOID;
typedef void* PVOID;
typedef unsigned (*LPTHREAD_START_ROUTINE)(void*);
typedef long long* PLONGLONG;
typedef void* HGLOBAL;

typedef struct tagPOINT {
  LONG x;
  LONG y;
} POINT, *PPOINT, *LPPOINT;

typedef struct tagRECT {
  LONG left;
  LONG top;
  LONG right;
  LONG bottom;
} RECT, *PRECT, *LPRECT;

typedef struct tagSIZE {
  LONG cx;
  LONG cy;
} SIZE, *PSIZE, *LPSIZE;

typedef struct _MEMORYSTATUS {
  DWORD dwLength;
  DWORD dwMemoryLoad;
  DWORD dwTotalPhys;
  DWORD dwAvailPhys;
  DWORD dwTotalPageFile;
  DWORD dwAvailPageFile;
  DWORD dwTotalVirtual;
  DWORD dwAvailVirtual;
} MEMORYSTATUS, *LPMEMORYSTATUS;

typedef struct _GUID {
  unsigned long Data1;
  unsigned short Data2;
  unsigned short Data3;
  unsigned char Data4[8];
} GUID;

inline bool operator==(const GUID& a, const GUID& b) {
  return a.Data1 == b.Data1 && a.Data2 == b.Data2 && a.Data3 == b.Data3 &&
         std::memcmp(a.Data4, b.Data4, sizeof(a.Data4)) == 0;
}

typedef struct _LARGE_INTEGER {
  LONGLONG QuadPart;
} LARGE_INTEGER, *PLARGE_INTEGER;

typedef struct _FILETIME {
  DWORD dwLowDateTime;
  DWORD dwHighDateTime;
} FILETIME;

typedef struct _SYSTEMTIME {
  WORD wYear;
  WORD wMonth;
  WORD wDayOfWeek;
  WORD wDay;
  WORD wHour;
  WORD wMinute;
  WORD wSecond;
  WORD wMilliseconds;
} SYSTEMTIME, *PSYSTEMTIME, *LPSYSTEMTIME;

typedef struct _OSVERSIONINFOA {
  DWORD dwOSVersionInfoSize;
  DWORD dwMajorVersion;
  DWORD dwMinorVersion;
  DWORD dwBuildNumber;
  DWORD dwPlatformId;
} OSVERSIONINFOA, OSVERSIONINFO, *LPOSVERSIONINFOA;

typedef struct tagMSG {
  HWND hwnd;
  UINT message;
  WPARAM wParam;
  LPARAM lParam;
  DWORD time;
  POINT pt;
} MSG, *PMSG, *LPMSG;

typedef struct tagPALETTEENTRY {
  BYTE peRed;
  BYTE peGreen;
  BYTE peBlue;
  BYTE peFlags;
} PALETTEENTRY;

typedef struct tagLOGFONTA {
  LONG lfHeight;
  LONG lfWidth;
  LONG lfEscapement;
  LONG lfOrientation;
  LONG lfWeight;
  BYTE lfItalic;
  BYTE lfUnderline;
  BYTE lfStrikeOut;
  BYTE lfCharSet;
  BYTE lfOutPrecision;
  BYTE lfClipPrecision;
  BYTE lfQuality;
  BYTE lfPitchAndFamily;
  CHAR lfFaceName[32];
} LOGFONTA, *PLOGFONTA, *LPLOGFONTA;
typedef LOGFONTA LOGFONT;

#ifndef WINAPI
#define WINAPI
#endif
#ifndef CALLBACK
#define CALLBACK
#endif
#ifndef __stdcall
#define __stdcall
#endif
#ifndef STDCALL
#define STDCALL __stdcall
#endif

typedef LRESULT(CALLBACK *WNDPROC)(HWND, UINT, WPARAM, LPARAM);

#ifndef MAKEINTRESOURCEA
#define MAKEINTRESOURCEA(i) ((LPSTR)((ULONG_PTR)((WORD)(i))))
#endif
#ifndef MAKEINTRESOURCE
#define MAKEINTRESOURCE MAKEINTRESOURCEA
#endif

#ifndef TRUE
#define TRUE 1
#endif
#ifndef FALSE
#define FALSE 0
#endif

#ifndef INFINITE
#define INFINITE 0xFFFFFFFFu
#endif

#ifndef S_OK
#define S_OK ((HRESULT)0L)
#endif
#ifndef S_FALSE
#define S_FALSE ((HRESULT)1L)
#endif
#ifndef E_FAIL
#define E_FAIL ((HRESULT)0x80004005L)
#endif
#ifndef E_NOTIMPL
#define E_NOTIMPL ((HRESULT)0x80004001L)
#endif

// int, not long: Windows HRESULT is 32 bits, and on LP64 a 64-bit HRESULT
// makes every 0x8....... constant positive, so FAILED() answers false for
// E_FAIL, E_NOTIMPL and every DSERR_*. Soft-fail paths written against
// FAILED() -- InitDirectSound here, InitDirectShow in dshow.h -- would run on
// as if the call had succeeded.
typedef int HRESULT;
#define FAILED(hr) (((HRESULT)(hr)) < 0)
#define SUCCEEDED(hr) (((HRESULT)(hr)) >= 0)

#define MAKEWORD(a, b) ((WORD)(((BYTE)(a)) | ((WORD)((BYTE)(b))) << 8))
#define MAKELONG(a, b) ((LONG)(((WORD)(a)) | ((DWORD)((WORD)(b))) << 16))
#define LOWORD(l) ((WORD)((DWORD)(l) & 0xffff))
#define HIWORD(l) ((WORD)(((DWORD)(l) >> 16) & 0xffff))
#define LOBYTE(w) ((BYTE)((DWORD)(w) & 0xff))
#define HIBYTE(w) ((BYTE)(((DWORD)(w) >> 8) & 0xff))

#define WAIT_OBJECT_0 0
#define WAIT_TIMEOUT 258L
#define WAIT_ABANDONED 0x00000080L

#define MB_OK 0x00000000L
#define MB_SYSTEMMODAL 0x00001000L

#define WM_APP 0x8000
#define WM_CLOSE 0x0010
#define WM_QUIT 0x0012
#define WM_CHAR 0x0102
#define WM_PAINT 0x000F
#define WM_SIZE 0x0005
#define WM_MOVE 0x0003
#define WM_ACTIVATEAPP 0x001C
#define WM_SYSCOMMAND 0x0112
#define WM_SYSKEYDOWN 0x0104
#define WM_DISPLAYCHANGE 0x007E
#define WM_IME_SETCONTEXT 0x0281
#define SC_SCREENSAVE 0xF140
#define SC_MONITORPOWER 0xF170
#define PM_REMOVE 0x0001
#define WS_CAPTION 0x00C00000L
#define WS_SYSMENU 0x00080000L
#define WS_MINIMIZEBOX 0x00020000L
#define SWP_NOZORDER 0x0004
#define SWP_NOACTIVATE 0x0010
#define GWL_STYLE (-16)
#define GWL_EXSTYLE (-20)
#define BLACK_BRUSH 4
#ifndef IDC_ARROW
#define IDC_ARROW MAKEINTRESOURCE(32512)
#endif

#define INVALID_HANDLE_VALUE ((HANDLE)(LONG_PTR)-1)

#ifndef __isascii
#define __isascii isascii
#endif

#define FW_NORMAL 400
#define FW_BOLD 700

struct IUnknown {
  virtual HRESULT QueryInterface(const GUID&, void**) { return E_NOTIMPL; }
  virtual ULONG AddRef() { return 1; }
  virtual ULONG Release() { return 1; }
};

struct IDirectPlay8Peer;
struct IDirectPlay8Address;
typedef DWORD DPNID;

inline HANDLE CreateMutex(LPVOID, BOOL, LPCSTR) { return (HANDLE)1; }
inline DWORD WaitForSingleObject(HANDLE, DWORD) { return WAIT_OBJECT_0; }
inline BOOL ReleaseMutex(HANDLE) { return TRUE; }
inline HANDLE CreateThread(LPVOID, DWORD, LPTHREAD_START_ROUTINE, LPVOID, DWORD, LPDWORD id) {
  if (id) *id = 0;
  return (HANDLE)1;
}
inline BOOL CloseHandle(HANDLE) { return TRUE; }
inline BOOL TerminateThread(HANDLE, DWORD) { return TRUE; }
inline HANDLE CreateEvent(LPVOID, BOOL, BOOL, LPCSTR) { return (HANDLE)2; }

// winnt.h writes (0x80000000L), which a 32-bit long cannot hold, so on Windows
// the literal is unsigned long. LP64's long holds it, and the bare literal would
// turn signed. The cast keeps Windows' type. GENERIC_WRITE fits a long on both.
#define GENERIC_READ ((DWORD)0x80000000L)
#define GENERIC_WRITE (0x40000000L)
#define CREATE_ALWAYS 2
#define OPEN_EXISTING 3
#define FILE_ATTRIBUTE_NORMAL 0x00000080
#define INVALID_FILE_SIZE ((DWORD)0xFFFFFFFF)

struct _SECURITY_ATTRIBUTES;
typedef struct _SECURITY_ATTRIBUTES* LPSECURITY_ATTRIBUTES;
struct _OVERLAPPED;
typedef struct _OVERLAPPED* LPOVERLAPPED;

inline HANDLE CreateFileA(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE) {
  return INVALID_HANDLE_VALUE;
}
#ifndef CreateFile
#define CreateFile CreateFileA
#endif
inline DWORD GetFileSize(HANDLE, LPDWORD) { return INVALID_FILE_SIZE; }
// Win32 zeroes the count before any error check, and CPixelbit::Save compares
// WriteFile's count against the size it asked for without looking at the
// return value, so these must write the count even though they fail.
inline BOOL ReadFile(HANDLE, LPVOID, DWORD, LPDWORD count, LPOVERLAPPED) {
  if (count) *count = 0;
  return FALSE;
}
inline BOOL WriteFile(HANDLE, LPCVOID, DWORD, LPDWORD count, LPOVERLAPPED) {
  if (count) *count = 0;
  return FALSE;
}
inline void GlobalMemoryStatus(LPMEMORYSTATUS ms) {
  if (ms) {
    ms->dwLength = sizeof(MEMORYSTATUS);
    ms->dwMemoryLoad = 0;
    ms->dwTotalPhys = 1u << 30;
    ms->dwAvailPhys = 1u << 29;
    ms->dwTotalPageFile = ms->dwTotalPhys;
    ms->dwAvailPageFile = ms->dwAvailPhys;
    ms->dwTotalVirtual = ms->dwTotalPhys;
    ms->dwAvailVirtual = ms->dwAvailPhys;
  }
}
inline BOOL QueryPerformanceFrequency(LARGE_INTEGER* li) {
  if (!li) return FALSE;
  li->QuadPart = 1000000;
  return TRUE;
}
inline BOOL QueryPerformanceCounter(LARGE_INTEGER* li) {
  if (!li) return FALSE;
  li->QuadPart = 0;
  return TRUE;
}
inline void GetLocalTime(LPSYSTEMTIME st) {
  if (!st) return;
  std::memset(st, 0, sizeof(*st));
  std::time_t now = std::time(nullptr);
  std::tm local{};
#if defined(_WIN32)
  localtime_s(&local, &now);
#else
  localtime_r(&now, &local);
#endif
  st->wYear = static_cast<WORD>(local.tm_year + 1900);
  st->wMonth = static_cast<WORD>(local.tm_mon + 1);
  st->wDayOfWeek = static_cast<WORD>(local.tm_wday);
  st->wDay = static_cast<WORD>(local.tm_mday);
  st->wHour = static_cast<WORD>(local.tm_hour);
  st->wMinute = static_cast<WORD>(local.tm_min);
  st->wSecond = static_cast<WORD>(local.tm_sec);
  st->wMilliseconds = 0;
}
inline BOOL GetVersionExA(LPOSVERSIONINFOA vi) {
  if (!vi) return FALSE;
  vi->dwMajorVersion = 0;
  vi->dwMinorVersion = 0;
  vi->dwBuildNumber = 0;
  vi->dwPlatformId = 0;
  return TRUE;
}
inline BOOL GetVersionEx(LPOSVERSIONINFOA vi) { return GetVersionExA(vi); }
inline void OutputDebugStringA(LPCSTR s) {
  // Win32 hands this to an attached debugger. Nothing attaches here, so a bare
  // no-op would drop every Debug() call that has no -dbf log file behind it --
  // lib/debug.cpp only reaches OutputDebugString when g_debugDest is empty.
  if (s) std::fputs(s, stderr);
}
inline void OutputDebugString(LPCSTR s) { OutputDebugStringA(s); }
inline HWND GetActiveWindow() { return nullptr; }
inline int MessageBoxA(HWND, LPCSTR, LPCSTR, UINT) { return 0; }
inline int MessageBox(HWND h, LPCSTR t, LPCSTR c, UINT u) { return MessageBoxA(h, t, c, u); }
inline BOOL SetCurrentDirectoryA(LPCSTR) { return TRUE; }
inline BOOL SetCurrentDirectory(LPCSTR p) { return SetCurrentDirectoryA(p); }
// Failure (0) with an empty buffer rather than getcwd(): which directory
// LoadMusic hands DirectMusic as its search path is for the BGM backend to
// decide, and path-seams.md keeps this caller out of #4 until then. LoadMusic
// ignores the result.
inline DWORD GetCurrentDirectoryA(DWORD n, LPSTR buf) {
  if (buf && n) buf[0] = 0;
  return 0;
}
inline DWORD GetCurrentDirectory(DWORD n, LPSTR buf) { return GetCurrentDirectoryA(n, buf); }
// The message queue and window table live in port/rs2_msg.cpp (#205).
BOOL PeekMessageA(LPMSG, HWND, UINT, UINT, UINT);
BOOL GetMessageA(LPMSG, HWND, UINT, UINT);
inline BOOL TranslateMessage(const MSG*) { return FALSE; }
LRESULT DispatchMessageA(const MSG*);
BOOL PostMessageA(HWND, UINT, WPARAM, LPARAM);
inline BOOL PostMessage(HWND h, UINT m, WPARAM w, LPARAM l) { return PostMessageA(h, m, w, l); }
inline LRESULT DefWindowProcA(HWND, UINT, WPARAM, LPARAM) { return 0; }
inline ATOM RegisterClassA(void*) { return 1; }
HWND CreateWindowExA(DWORD, LPCSTR, LPCSTR, DWORD, int, int, int, int, HWND, HANDLE, HINSTANCE, LPVOID);
#ifndef PeekMessage
#define PeekMessage PeekMessageA
#endif
#ifndef GetMessage
#define GetMessage GetMessageA
#endif
#ifndef DispatchMessage
#define DispatchMessage DispatchMessageA
#endif
#ifndef DefWindowProc
#define DefWindowProc DefWindowProcA
#endif
#ifndef CreateWindowEx
#define CreateWindowEx CreateWindowExA
#endif
#ifndef CreateWindow
#define CreateWindow(lpClassName, lpWindowName, dwStyle, x, y, nWidth, nHeight, hWndParent, hMenu, hInstance, lpParam) \
  CreateWindowExA(0L, lpClassName, lpWindowName, dwStyle, x, y, nWidth, nHeight, hWndParent, hMenu, hInstance, lpParam)
#endif
inline BOOL ShowWindow(HWND, int) { return TRUE; }
inline BOOL UpdateWindow(HWND) { return TRUE; }
inline HDC GetDC(HWND) { return nullptr; }
inline int ReleaseDC(HWND, HDC) { return 0; }
BOOL GetClientRect(HWND, LPRECT);
inline BOOL MoveWindow(HWND, int, int, int, int, BOOL) { return TRUE; }
BOOL DestroyWindow(HWND);
void PostQuitMessage(int);
#ifndef GMEM_MOVEABLE
#define GMEM_MOVEABLE 0x0002
#endif
#ifndef GMEM_DDESHARE
#define GMEM_DDESHARE 0x2000
#endif
#define GMEM_ZEROINIT 0x0040
#define GMEM_SHARE GMEM_DDESHARE
#define GHND (GMEM_MOVEABLE | GMEM_ZEROINIT)
#ifndef CF_TEXT
#define CF_TEXT 1
#endif
#define CF_DIB 8

inline HGLOBAL GlobalAlloc(UINT, SIZE_T) { return nullptr; }
inline LPVOID GlobalLock(HGLOBAL) { return nullptr; }
inline BOOL GlobalUnlock(HGLOBAL) { return TRUE; }
inline HGLOBAL GlobalFree(HGLOBAL h) { return h; }
inline BOOL OpenClipboard(HWND) { return FALSE; }
inline BOOL CloseClipboard() { return TRUE; }
inline HANDLE SetClipboardData(UINT, HANDLE) { return nullptr; }
inline HANDLE GetClipboardData(UINT) { return nullptr; }
inline BOOL EmptyClipboard() { return TRUE; }
inline LPSTR lstrcpyA(LPSTR dest, LPCSTR src) {
  if (!dest) return dest;
  if (!src) {
    dest[0] = '\0';
    return dest;
  }
  return std::strcpy(dest, src);
}
inline LPSTR lstrcpy(LPSTR dest, LPCSTR src) { return lstrcpyA(dest, src); }
inline int lstrlenA(LPCSTR s) { return s ? (int)std::strlen(s) : 0; }
inline int lstrlen(LPCSTR s) { return lstrlenA(s); }
#define CP_ACP 0
inline int MultiByteToWideChar(UINT, DWORD, LPCSTR src, int, WCHAR* dst, int dstlen) {
  if (!src || !dst || dstlen <= 0) return 0;
  dst[0] = 0;
  return 1;
}
inline int wsprintfA(LPSTR dest, LPCSTR fmt, ...) {
  if (!dest || !fmt) return 0;
  va_list ap;
  va_start(ap, fmt);
  int n = std::vsprintf(dest, fmt, ap);
  va_end(ap);
  return n;
}
inline int wsprintf(LPSTR dest, LPCSTR fmt, ...) {
  if (!dest || !fmt) return 0;
  va_list ap;
  va_start(ap, fmt);
  int n = std::vsprintf(dest, fmt, ap);
  va_end(ap);
  return n;
}
inline LPSTR CharNextA(LPCSTR p) { return (LPSTR)(p + 1); }
inline LPSTR CharPrevA(LPCSTR start, LPCSTR p) { return (p > start) ? (LPSTR)(p - 1) : (LPSTR)start; }
inline LPSTR CharNext(LPCSTR p) { return CharNextA(p); }
inline LPSTR CharPrev(LPCSTR s, LPCSTR p) { return CharPrevA(s, p); }
inline HRESULT CoInitialize(LPVOID) { return S_OK; }
inline void CoUninitialize() {}
#define CLSCTX_INPROC_SERVER 1
#define CLSCTX_INPROC_HANDLER 2
#define CLSCTX_INPROC (CLSCTX_INPROC_SERVER | CLSCTX_INPROC_HANDLER)
inline HRESULT CoCreateInstance(const GUID&, LPVOID, DWORD, const GUID&, LPVOID*) { return E_NOTIMPL; }

typedef BYTE* PBYTE;
typedef unsigned char* PUCHAR;
typedef void* HMODULE;
typedef int (*FARPROC)();
typedef void* HBRUSH;
typedef void* HPEN;
typedef void* HRGN;

typedef struct tagWNDCLASSEXA {
  UINT cbSize;
  UINT style;
  WNDPROC lpfnWndProc;
  int cbClsExtra;
  int cbWndExtra;
  HINSTANCE hInstance;
  HICON hIcon;
  HCURSOR hCursor;
  HBRUSH hbrBackground;
  LPCSTR lpszMenuName;
  LPCSTR lpszClassName;
  HICON hIconSm;
} WNDCLASSEXA, WNDCLASSEX, *PWNDCLASSEXA, *LPWNDCLASSEX;

typedef struct tagPAINTSTRUCT {
  HDC hdc;
  BOOL fErase;
  RECT rcPaint;
  BOOL fRestore;
  BOOL fIncUpdate;
  BYTE rgbReserved[32];
} PAINTSTRUCT, *PPAINTSTRUCT, *LPPAINTSTRUCT;

ATOM RegisterClassExA(const WNDCLASSEXA *);
inline ATOM RegisterClassEx(const WNDCLASSEX *wc) { return RegisterClassExA(wc); }
inline HICON LoadIconA(HINSTANCE, LPCSTR) { return nullptr; }
inline HICON LoadIcon(HINSTANCE i, LPCSTR n) { return LoadIconA(i, n); }
inline HCURSOR LoadCursorA(HINSTANCE, LPCSTR) { return nullptr; }
inline HCURSOR LoadCursor(HINSTANCE i, LPCSTR n) { return LoadCursorA(i, n); }
inline HGDIOBJ GetStockObject(int) { return nullptr; }
inline HWND GetDesktopWindow() { return (HWND)1; }
inline BOOL GetWindowRect(HWND, LPRECT rc) {
  if (rc) {
    rc->left = 0;
    rc->top = 0;
    rc->right = 0;
    rc->bottom = 0;
  }
  return TRUE;
}
inline BOOL SetRect(LPRECT rc, int left, int top, int right, int bottom) {
  rc->left = left;
  rc->top = top;
  rc->right = right;
  rc->bottom = bottom;
  return TRUE;
}
inline HMENU GetMenu(HWND) { return nullptr; }
inline BOOL AdjustWindowRectEx(LPRECT, DWORD, BOOL, DWORD) { return TRUE; }
inline BOOL SetWindowPos(HWND, HWND, int, int, int, int, UINT) { return TRUE; }
inline LONG GetWindowLongA(HWND, int) { return 0; }
inline LONG GetWindowLong(HWND h, int i) { return GetWindowLongA(h, i); }
inline HDC BeginPaint(HWND, LPPAINTSTRUCT ps) {
  if (ps) std::memset(ps, 0, sizeof(*ps));
  return nullptr;
}
inline BOOL EndPaint(HWND, const PAINTSTRUCT *) { return TRUE; }
inline BOOL SetWindowTextA(HWND, LPCSTR) { return TRUE; }
inline BOOL SetWindowText(HWND h, LPCSTR s) { return SetWindowTextA(h, s); }
LRESULT SendMessageA(HWND, UINT, WPARAM, LPARAM);
inline LRESULT SendMessage(HWND h, UINT m, WPARAM w, LPARAM l) { return SendMessageA(h, m, w, l); }

typedef struct tagBITMAPINFOHEADER {
  DWORD biSize;
  LONG biWidth;
  LONG biHeight;
  WORD biPlanes;
  WORD biBitCount;
  DWORD biCompression;
  DWORD biSizeImage;
  LONG biXPelsPerMeter;
  LONG biYPelsPerMeter;
  DWORD biClrUsed;
  DWORD biClrImportant;
} BITMAPINFOHEADER, *LPBITMAPINFOHEADER, *PBITMAPINFOHEADER;

// Declared as wingdi.h declares it, pack(2) included, yet with DWORD 8 bytes
// wide on LP64 this is 22 bytes rather than the 14 of a .bmp file header, just
// as BITMAPINFOHEADER above is 80 rather than 40. CPixelbit takes sizeof of
// both as on-disk offsets, so it reads and writes the wrong layout here. Do not
// repack or hand-size either struct to hide that: the width comes from the
// DWORD / LONG typedefs, and changing those is #155's decision.
#pragma pack(push, 2)
typedef struct tagBITMAPFILEHEADER {
  WORD bfType;
  DWORD bfSize;
  WORD bfReserved1;
  WORD bfReserved2;
  DWORD bfOffBits;
} BITMAPFILEHEADER, *LPBITMAPFILEHEADER, *PBITMAPFILEHEADER;
#pragma pack(pop)

typedef struct tagBITMAPINFO {
  BITMAPINFOHEADER bmiHeader;
  PALETTEENTRY bmiColors[1];
} BITMAPINFO, *LPBITMAPINFO, *PBITMAPINFO;

typedef struct _RTL_CRITICAL_SECTION {
  void* DebugInfo;
  LONG LockCount;
  LONG RecursionCount;
  HANDLE OwningThread;
  HANDLE LockSemaphore;
  ULONG_PTR SpinCount;
} CRITICAL_SECTION, *LPCRITICAL_SECTION;

#ifndef ZeroMemory
#define ZeroMemory(dest, size) memset((dest), 0, (size))
#endif
#ifndef CopyMemory
#define CopyMemory(dest, src, size) memcpy((dest), (src), (size))
#endif
#ifndef strcmpi
#define strcmpi strcasecmp
#endif
#ifndef _strcmpi
#define _strcmpi strcasecmp
#endif

typedef DWORD COLORREF;
typedef HANDLE HLOCAL;
typedef char* LPTSTR;

#ifndef RGB
#define RGB(r, g, b) \
  ((COLORREF)(((BYTE)(r) | ((WORD)((BYTE)(g)) << 8)) | (((DWORD)(BYTE)(b)) << 16)))
#endif
#ifndef GetRValue
#define GetRValue(rgb) ((BYTE)((rgb) & 0xff))
#endif
#ifndef GetGValue
#define GetGValue(rgb) ((BYTE)(((WORD)(rgb) >> 8) & 0xff))
#endif
#ifndef GetBValue
#define GetBValue(rgb) ((BYTE)(((rgb) >> 16) & 0xff))
#endif

#define OFN_OVERWRITEPROMPT 0x00000002
#define OFN_HIDEREADONLY 0x00000004
#define OFN_FILEMUSTEXIST 0x00001000

typedef struct tagOPENFILENAMEA {
  DWORD lStructSize;
  HWND hwndOwner;
  LPCSTR lpstrFilter;
  DWORD nFilterIndex;
  LPCSTR lpstrDefExt;
  DWORD nMaxFile;
  LPSTR lpstrFile;
  DWORD Flags;
} OPENFILENAMEA, OPENFILENAME, *LPOPENFILENAME;

inline BOOL GetOpenFileNameA(OPENFILENAME *) { return FALSE; }
inline BOOL GetSaveFileNameA(OPENFILENAME *) { return FALSE; }
inline BOOL GetOpenFileName(OPENFILENAME *o) { return GetOpenFileNameA(o); }
inline BOOL GetSaveFileName(OPENFILENAME *o) { return GetSaveFileNameA(o); }

#define CC_RGBINIT 0x00000001
#define CC_FULLOPEN 0x00000002

typedef struct tagCHOOSECOLORA {
  DWORD lStructSize;
  HWND hwndOwner;
  COLORREF rgbResult;
  COLORREF *lpCustColors;
  DWORD Flags;
} CHOOSECOLORA, CHOOSECOLOR, *LPCHOOSECOLOR;

inline BOOL ChooseColorA(CHOOSECOLOR *) { return FALSE; }
inline BOOL ChooseColor(CHOOSECOLOR *c) { return ChooseColorA(c); }

#define FORMAT_MESSAGE_ALLOCATE_BUFFER 0x00000100
#define FORMAT_MESSAGE_IGNORE_INSERTS 0x00000200
#define FORMAT_MESSAGE_FROM_SYSTEM 0x00001000
#define LANG_NEUTRAL 0x00
#define SUBLANG_DEFAULT 0x01
#ifndef MAKELANGID
#define MAKELANGID(p, s) ((WORD)((((WORD)(s)) << 10) | (WORD)(p)))
#endif

inline DWORD FormatMessageA(DWORD, LPCVOID, DWORD, DWORD, LPSTR, DWORD, va_list *) {
  return 0;
}
inline DWORD FormatMessage(DWORD f, LPCVOID s, DWORD m, DWORD l, LPSTR b, DWORD n,
                           va_list *a) {
  return FormatMessageA(f, s, m, l, b, n, a);
}
inline HLOCAL LocalFree(HLOCAL) { return nullptr; }

#define MB_APPLMODAL 0x00000000L
#define MB_YESNO 0x00000004L
#define MB_YESNOCANCEL 0x00000003L
#define MB_ICONQUESTION 0x00000020L
#define IDYES 6
#define IDNO 7
#define IDCANCEL 2

#define BI_RGB 0L
#define BI_BITFIELDS 3L
#define DIB_RGB_COLORS 0
#define HALFTONE 4
#define COLORONCOLOR 3
#define SRCCOPY (DWORD)0x00CC0020
#define SHIFTJIS_CHARSET 128
#define DEFAULT_QUALITY 0
#define PROOF_QUALITY 2
#define OUT_DEFAULT_PRECIS 0
#define CLIP_DEFAULT_PRECIS 0
#define DEFAULT_PITCH 0
#define VARIABLE_PITCH 2
#define FF_DONTCARE 0x00
#define FF_MODERN 0x30
#define FW_REGULAR 400
#define DEFAULT_CHARSET 1
#define ANSI_CHARSET 0
#define MM_TEXT 1
#define TRANSPARENT 1
#define CLR_INVALID 0xFFFFFFFF

#define DT_LEFT 0x00000000
#define DT_EXPANDTABS 0x00000040
#define DT_NOCLIP 0x00000100
#define DT_CALCRECT 0x00000400
#define DT_NOPREFIX 0x00000800

#define SW_SHOW 5
#define SW_HIDE 0

void Sleep(DWORD);
inline int ShowCursor(BOOL) { return 0; }
inline BOOL ClientToScreen(HWND, LPPOINT) { return TRUE; }
inline BOOL ScreenToClient(HWND, LPPOINT) { return TRUE; }
inline BOOL ClipCursor(const RECT*) { return TRUE; }
inline BOOL DeleteObject(HANDLE) { return TRUE; }
inline HDC CreateCompatibleDC(HDC) { return nullptr; }
inline BOOL DeleteDC(HDC) { return TRUE; }
inline HANDLE SelectObject(HDC, HANDLE) { return nullptr; }
inline HMODULE LoadLibraryA(LPCSTR) { return nullptr; }
inline HMODULE LoadLibrary(LPCSTR p) { return LoadLibraryA(p); }
inline BOOL FreeLibrary(HMODULE) { return TRUE; }
inline void ExitProcess(UINT) {}
inline HFONT CreateFontA(int, int, int, int, int, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, LPCSTR) {
  return nullptr;
}
inline HFONT CreateFont(int h, int w, int e, int o, int wt, DWORD i, DWORD u, DWORD s, DWORD c, DWORD op, DWORD cl,
                        DWORD q, DWORD p, LPCSTR f) {
  return CreateFontA(h, w, e, o, wt, i, u, s, c, op, cl, q, p, f);
}
inline int SetStretchBltMode(HDC, int) { return 0; }
inline BOOL StretchBlt(HDC, int, int, int, int, HDC, int, int, int, int, DWORD) { return FALSE; }
inline BOOL BitBlt(HDC, int, int, int, int, HDC, int, int, DWORD) { return FALSE; }
inline int SetDIBitsToDevice(HDC, int, int, DWORD, DWORD, int, int, UINT, UINT, const void*, const BITMAPINFO*, UINT) {
  return 0;
}
inline int SetMapMode(HDC, int) { return 0; }
inline int SetBkMode(HDC, int) { return 0; }
inline COLORREF SetTextColor(HDC, COLORREF) { return CLR_INVALID; }
// DT_CALCRECT callers read the RECT back, but measuring text needs the font
// metrics of a GDI backend. Returning the failure value and leaving the RECT
// alone hands them the rectangle they initialized, not an invented size.
inline int DrawTextA(HDC, LPCSTR, int, LPRECT, UINT) { return 0; }
#ifndef DrawText
#define DrawText DrawTextA
#endif
inline BOOL TransparentBlt(HDC, int, int, int, int, HDC, int, int, int, int, UINT) { return FALSE; }
inline HBITMAP CreateDIBSection(HDC, const BITMAPINFO*, UINT, void** bits, HANDLE, DWORD) {
  if (bits) *bits = nullptr;
  return nullptr;
}
inline int GetObjectA(HANDLE, int, LPVOID) { return 0; }
BOOL WaitMessage();
inline DWORD GetTickCount() { return 0; }
inline void InitializeCriticalSection(LPCRITICAL_SECTION) {}
inline void DeleteCriticalSection(LPCRITICAL_SECTION) {}
inline void EnterCriticalSection(LPCRITICAL_SECTION) {}
inline void LeaveCriticalSection(LPCRITICAL_SECTION) {}
inline FARPROC GetProcAddress(HMODULE, LPCSTR) { return nullptr; }
inline DWORD GetLastError() { return 0; }

#define MAX_PATH 260
#ifndef _MAX_PATH
#define _MAX_PATH 260
#endif

inline HMODULE GetModuleHandleA(LPCSTR) { return (HMODULE)1; }
inline HMODULE GetModuleHandle(LPCSTR p) { return GetModuleHandleA(p); }
DWORD GetModuleFileNameA(HMODULE, LPSTR, DWORD);
inline DWORD GetModuleFileName(HMODULE m, LPSTR b, DWORD s) {
  return GetModuleFileNameA(m, b, s);
}

#ifndef __argc
inline int rs2_argument_count = 0;
inline char** rs2_arguments = nullptr;
inline void rs2_set_args(int argc, char** argv) {
  rs2_argument_count = argc;
  rs2_arguments = argv;
}
inline int rs2_argc() { return rs2_argument_count; }
inline char** rs2_argv() { return rs2_arguments; }
#define __argc rs2_argc()
#define __argv rs2_argv()
#endif

#define CLSID_DirectPlay8Peer GUID{}
#define IID_IDirectPlay8Peer GUID{}
