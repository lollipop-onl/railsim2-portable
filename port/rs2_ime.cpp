// Text input for one focused edit box.

#include "rs2_ime.h"

#include "rs2_text.h"

#include <algorithm>
#include <cstring>
#include <string>

#if RS2_HAVE_SDL2
#include "ffp_window.h"
#include <SDL.h>
#endif

namespace {

std::string g_composition_utf8;
std::string g_result_utf8;
std::string g_commits;
#if !RS2_HAVE_SDL2
std::string g_test_clipboard;
#endif
bool g_editing = false;
int g_open = 0;

const char *as_cstr(const std::string &s) { return s.c_str(); }

int copy_cp932(const std::string &utf8, void *buf, unsigned buf_size) {
	const std::string cp932 = rs2_utf8_to_cp932_lossless(utf8.c_str());
	const unsigned n = static_cast<unsigned>(cp932.size());
	if (!buf || buf_size == 0) return static_cast<int>(n);
	const unsigned copy = std::min(n, buf_size);
	if (copy > 0) std::memcpy(buf, cp932.data(), copy);
	return static_cast<int>(copy);
}

}  // namespace

bool rs2_clipboard_copy(const std::string &cp932) {
	if (cp932.empty()) return false;
	const auto utf8 = rs2_cp932_to_utf8(cp932.c_str());
	if (rs2_utf8_to_cp932_lossless(utf8.c_str()) != cp932) return false;
#if RS2_HAVE_SDL2
	return SDL_SetClipboardText(utf8.c_str()) == 0;
#else
	g_test_clipboard = utf8;
	return true;
#endif
}

std::string rs2_clipboard_paste() {
#if RS2_HAVE_SDL2
	char *text = SDL_GetClipboardText();
	if (!text) return {};
	std::string utf8(text);
	SDL_free(text);
#else
	std::string utf8 = g_test_clipboard;
#endif
	const auto end = utf8.find_first_of("\r\n");
	if (end != std::string::npos) utf8.resize(end);
	std::replace(utf8.begin(), utf8.end(), '\t', ' ');
	return rs2_utf8_to_cp932_lossless(utf8.c_str());
}

void rs2_ime_backend_reset() {
	g_composition_utf8.clear();
	g_result_utf8.clear();
	g_commits.clear();
}

void rs2_ime_backend_set_composition(const char *utf8) {
	g_composition_utf8 = utf8 ? utf8 : "";
}

void rs2_ime_backend_commit(const char *utf8) {
	g_result_utf8 = utf8 ? utf8 : "";
	if (g_editing) g_commits += rs2_utf8_to_cp932_lossless(utf8);
	g_composition_utf8.clear();
}

void rs2_ime_backend_clear() { rs2_ime_backend_reset(); }

void rs2_ime_stub_set_composition(const char *utf8) {
	rs2_ime_backend_set_composition(utf8);
}

void rs2_ime_stub_commit(const char *utf8) { rs2_ime_backend_commit(utf8); }

void rs2_ime_stub_clear() { rs2_ime_backend_clear(); }

void rs2_ime_reset() { rs2_ime_backend_reset(); }

void rs2_ime_start() {
	rs2_ime_reset();
	g_editing = true;
#if RS2_HAVE_SDL2
	if (SDL_WasInit(SDL_INIT_VIDEO)) SDL_StartTextInput();
#endif
}

void rs2_ime_stop() {
	if (!g_editing) return;
	g_editing = false;
#if RS2_HAVE_SDL2
	if (SDL_WasInit(SDL_INIT_VIDEO)) SDL_StopTextInput();
#endif
	rs2_ime_reset();
}

void rs2_ime_set_position(int x, int y, int height) {
#if RS2_HAVE_SDL2
	if (g_editing && SDL_WasInit(SDL_INIT_VIDEO)) {
		const auto fit = rs2_window_client();
		fit.to_window(x, y);
		if (fit.h) height = std::max(1, height * fit.h / fit.height);
		SDL_Rect rect{x, y, 1, height};
		SDL_SetTextInputRect(&rect);
	}
#else
	(void)x;
	(void)y;
	(void)height;
#endif
}

#if RS2_HAVE_SDL2
void rs2_ime_event(const SDL_Event &e) {
	if (!g_editing) return;
	switch (e.type) {
	case SDL_TEXTEDITING:
		rs2_ime_backend_set_composition(e.edit.text);
		break;
	case SDL_TEXTINPUT:
		rs2_ime_backend_commit(e.text.text);
		break;
#if SDL_VERSION_ATLEAST(2, 0, 22)
	case SDL_TEXTEDITING_EXT:
		rs2_ime_backend_set_composition(e.editExt.text);
		SDL_free(e.editExt.text);
		break;
#endif
	}
}
#endif

void rs2_ime_poll() {
#if RS2_HAVE_SDL2
	if (!g_editing) {
		SDL_FlushEvents(SDL_TEXTEDITING, SDL_MOUSEMOTION - 1);
		return;
	}
	SDL_Event events[32];
	int count;
	while ((count = SDL_PeepEvents(events, 32, SDL_GETEVENT, SDL_TEXTEDITING,
	                               SDL_MOUSEMOTION - 1)) > 0) {
		for (int i = 0; i < count; ++i) rs2_ime_event(events[i]);
	}
#endif
}

std::string rs2_ime_take_commit_cp932() {
	std::string commits;
	commits.swap(g_commits);
	return commits;
}

void rs2_ime_set_open(int open) { g_open = open ? 1 : 0; }

int rs2_ime_is_open() { return g_open; }

void rs2_ime_hide() {
	// No OS IME window in the record-only stub. SDL later hides UI.
}

const char *rs2_ime_composition_utf8() { return as_cstr(g_composition_utf8); }

const char *rs2_ime_result_utf8() { return as_cstr(g_result_utf8); }

int rs2_ime_get_composition_string_a(unsigned dw_index, void *buf,
                                     unsigned buf_size) {
	switch (dw_index) {
	case RS2_IME_GCS_COMPSTR:
		return copy_cp932(g_composition_utf8, buf, buf_size);
	case RS2_IME_GCS_RESULTSTR:
		return copy_cp932(g_result_utf8, buf, buf_size);
	case RS2_IME_GCS_COMPATTR:
	case RS2_IME_GCS_COMPCLAUSE:
	case RS2_IME_GCS_CURSORPOS:
		// No clause / attr / caret in the record-only stub. SDL later.
		return 0;
	default:
		return 0;
	}
}
