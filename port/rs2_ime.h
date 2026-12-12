// SDL text input and the injected check backend (#9 / #100).
// SDL composition and result strings stay in UTF-8. Edit controls use CP932.

#pragma once

#include <string>

void rs2_ime_start();
void rs2_ime_stop();
void rs2_ime_set_position(int x, int y, int height);
void rs2_ime_poll();
#if RS2_HAVE_SDL2
union SDL_Event;
void rs2_ime_event(const SDL_Event &event);
#endif
std::string rs2_ime_take_commit_cp932();

// Single-line text fields store CP932. SDL owns UTF-8 clipboard text.
bool rs2_clipboard_copy(const std::string &cp932);
std::string rs2_clipboard_paste();

// Win32 ImmGetCompositionString dwIndex values used by CEditBox.
// Same numbers as <imm.h>; stub/imm.h does not define these yet.
enum {
	RS2_IME_GCS_COMPSTR = 0x0008,
	RS2_IME_GCS_COMPATTR = 0x0010,
	RS2_IME_GCS_COMPCLAUSE = 0x0020,
	RS2_IME_GCS_CURSORPOS = 0x0080,
	RS2_IME_GCS_RESULTSTR = 0x0800
};

// Win32 IME composition attributes used by CEditBox::ScanInput / Render.
enum {
	RS2_IME_ATTR_INPUT = 0x00,
	RS2_IME_ATTR_TARGET_CONVERTED = 0x01
};

// --- shared backend ---

void rs2_ime_backend_reset();
void rs2_ime_backend_set_composition(const char *utf8);
void rs2_ime_backend_commit(const char *utf8);
void rs2_ime_backend_clear();

// Injected TEXTINPUT / composition for the stub / ctest. SDL backend can no-op
// these.
void rs2_ime_stub_set_composition(const char *utf8);
void rs2_ime_stub_commit(const char *utf8);
void rs2_ime_stub_clear();

void rs2_ime_reset();

// ImmSetOpenStatus / ImmGetOpenStatus stand-in. Independent of composition
// buffers. 0 = off, non-zero = on. Default off. rs2_ime_reset does not
// change this flag.
void rs2_ime_set_open(int open);
int rs2_ime_is_open();

// ImmGetDefaultIMEWnd + SendMessage(WM_CLOSE) stand-in. Hide OS IME UI
// so CEditBox draws composition. Does not change open status or
// composition / result buffers. Record-only stub is a no-op.
void rs2_ime_hide();

// UTF-8 views (in-process ADR). Never null; empty when none.
const char *rs2_ime_composition_utf8();
const char *rs2_ime_result_utf8();

// ImmGetCompositionStringA-equivalent: CP932 bytes for COMPSTR / RESULTSTR.
// buf == NULL or buf_size == 0 -> required byte count (no NUL).
// Otherwise copy min(n, buf_size) bytes (no NUL) and return copied count.
// Unknown index returns 0.
int rs2_ime_get_composition_string_a(unsigned dw_index, void *buf,
                                     unsigned buf_size);
