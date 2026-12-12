// SDL2 keyboard/mouse/cursor backend (#122, parent #8).
// check/CI leave RS2_HAVE_SDL2 off; stub poll stays in rs2_input.cpp.
// This TU never creates an SDL window.

#include "rs2_input.h"

#ifndef RS2_HAVE_SDL2
#define RS2_HAVE_SDL2 0
#endif

#if RS2_HAVE_SDL2

#include "ffp_window.h"
#include "rs2_ime.h"

#include <dinput.h>
#include <SDL.h>

#include <cmath>
#include <cstring>

namespace {

int g_cur_x;
int g_cur_y;
bool g_capture;
bool g_relative;
unsigned char g_scan_to_dik[SDL_NUM_SCANCODES];
bool g_map_ready;

void init_scancode_map() {
	if (g_map_ready) return;

	g_scan_to_dik[SDL_SCANCODE_ESCAPE] = DIK_ESCAPE;
	g_scan_to_dik[SDL_SCANCODE_1] = DIK_1;
	g_scan_to_dik[SDL_SCANCODE_2] = DIK_2;
	g_scan_to_dik[SDL_SCANCODE_3] = DIK_3;
	g_scan_to_dik[SDL_SCANCODE_4] = DIK_4;
	g_scan_to_dik[SDL_SCANCODE_5] = DIK_5;
	g_scan_to_dik[SDL_SCANCODE_6] = DIK_6;
	g_scan_to_dik[SDL_SCANCODE_7] = DIK_7;
	g_scan_to_dik[SDL_SCANCODE_8] = DIK_8;
	g_scan_to_dik[SDL_SCANCODE_0] = DIK_0;
	g_scan_to_dik[SDL_SCANCODE_W] = DIK_W;
	g_scan_to_dik[SDL_SCANCODE_Y] = DIK_Y;
	g_scan_to_dik[SDL_SCANCODE_A] = DIK_A;
	g_scan_to_dik[SDL_SCANCODE_BACKSPACE] = DIK_BACK;
	g_scan_to_dik[SDL_SCANCODE_TAB] = DIK_TAB;
	g_scan_to_dik[SDL_SCANCODE_RETURN] = DIK_RETURN;
	g_scan_to_dik[SDL_SCANCODE_LCTRL] = DIK_LCONTROL;
	g_scan_to_dik[SDL_SCANCODE_S] = DIK_S;
	g_scan_to_dik[SDL_SCANCODE_D] = DIK_D;
	g_scan_to_dik[SDL_SCANCODE_F] = DIK_F;
	g_scan_to_dik[SDL_SCANCODE_X] = DIK_X;
	g_scan_to_dik[SDL_SCANCODE_C] = DIK_C;
	g_scan_to_dik[SDL_SCANCODE_V] = DIK_V;
	g_scan_to_dik[SDL_SCANCODE_B] = DIK_B;
	g_scan_to_dik[SDL_SCANCODE_N] = DIK_N;
	g_scan_to_dik[SDL_SCANCODE_M] = DIK_M;
	g_scan_to_dik[SDL_SCANCODE_Z] = DIK_Z;
	g_scan_to_dik[SDL_SCANCODE_LSHIFT] = DIK_LSHIFT;
	g_scan_to_dik[SDL_SCANCODE_SLASH] = DIK_SLASH;
	g_scan_to_dik[SDL_SCANCODE_RSHIFT] = DIK_RSHIFT;
	g_scan_to_dik[SDL_SCANCODE_LALT] = DIK_LALT;
	g_scan_to_dik[SDL_SCANCODE_SPACE] = DIK_SPACE;
	g_scan_to_dik[SDL_SCANCODE_F1] = DIK_F1;
	g_scan_to_dik[SDL_SCANCODE_F2] = DIK_F2;
	g_scan_to_dik[SDL_SCANCODE_F3] = DIK_F3;
	g_scan_to_dik[SDL_SCANCODE_F4] = DIK_F4;
	g_scan_to_dik[SDL_SCANCODE_F5] = DIK_F5;
	g_scan_to_dik[SDL_SCANCODE_F6] = DIK_F6;
	g_scan_to_dik[SDL_SCANCODE_F11] = DIK_F11;
	g_scan_to_dik[SDL_SCANCODE_F12] = DIK_F12;
	g_scan_to_dik[SDL_SCANCODE_HOME] = DIK_HOME;
	g_scan_to_dik[SDL_SCANCODE_UP] = DIK_UP;
	g_scan_to_dik[SDL_SCANCODE_PAGEUP] = DIK_PRIOR;
	g_scan_to_dik[SDL_SCANCODE_LEFT] = DIK_LEFT;
	g_scan_to_dik[SDL_SCANCODE_RIGHT] = DIK_RIGHT;
	g_scan_to_dik[SDL_SCANCODE_END] = DIK_END;
	g_scan_to_dik[SDL_SCANCODE_DOWN] = DIK_DOWN;
	g_scan_to_dik[SDL_SCANCODE_PAGEDOWN] = DIK_NEXT;
	g_scan_to_dik[SDL_SCANCODE_DELETE] = DIK_DELETE;
	g_scan_to_dik[SDL_SCANCODE_RCTRL] = DIK_RCONTROL;
#if defined(__APPLE__)
	g_scan_to_dik[SDL_SCANCODE_LGUI] = DIK_LCONTROL;
	g_scan_to_dik[SDL_SCANCODE_RGUI] = DIK_RCONTROL;
#endif
	g_scan_to_dik[SDL_SCANCODE_RALT] = DIK_RALT;
	g_scan_to_dik[SDL_SCANCODE_KP_0] = DIK_NUMPAD0;
	g_scan_to_dik[SDL_SCANCODE_KP_1] = DIK_NUMPAD1;
	g_scan_to_dik[SDL_SCANCODE_KP_2] = DIK_NUMPAD2;
	g_scan_to_dik[SDL_SCANCODE_KP_3] = DIK_NUMPAD3;
	g_scan_to_dik[SDL_SCANCODE_KP_4] = DIK_NUMPAD4;
	g_scan_to_dik[SDL_SCANCODE_KP_ENTER] = DIK_NUMPADENTER;

	g_map_ready = true;
}

SDL_Window *ffp_sdl_window() {
	return static_cast<SDL_Window *>(rs2_ffp_window_sdl_native());
}

// Win32 WHEEL_DELTA. DIMOUSESTATE.lZ and GetWheel() callers use this scale.
long drain_wheel() {
	double delta = 0;
	for (;;) {
		SDL_Event ev[16];
		const int n =
		    SDL_PeepEvents(ev, 16, SDL_GETEVENT, SDL_MOUSEWHEEL, SDL_MOUSEWHEEL);
		if (n <= 0) break;
		for (int i = 0; i < n; ++i) {
			double y = ev[i].wheel.y;
#if SDL_VERSION_ATLEAST(2, 0, 18)
			// sdl2-compat can report zero integer notches on a trackpad.
			if (ev[i].wheel.preciseY) y = ev[i].wheel.preciseY;
#endif
			if (ev[i].wheel.direction == SDL_MOUSEWHEEL_FLIPPED) y = -y;
			delta += y * 120;
		}
	}
	return std::lround(delta);
}

// State polling alone loses taps that begin and end between two frames.
// Consume these ranges only, leaving window and quit events for rs2_msg.
template <typename Fn>
void drain_presses(Uint32 first, Uint32 last, Fn on_press) {
	SDL_Event events[32];
	int n;
	while ((n = SDL_PeepEvents(events, 32, SDL_GETEVENT, first, last)) > 0) {
		for (int i = 0; i < n; ++i)
			if (events[i].type == first) on_press(events[i]);
	}
}

void read_client_cursor(SDL_Window *win, int *x, int *y) {
	if (SDL_GetMouseFocus() == win) {
		SDL_GetMouseState(x, y);
		return;
	}
	int gx = 0;
	int gy = 0;
	int wx = 0;
	int wy = 0;
	SDL_GetGlobalMouseState(&gx, &gy);
	SDL_GetWindowPosition(win, &wx, &wy);
	*x = gx - wx;
	*y = gy - wy;
}

}  // namespace

void rs2_input_backend_poll_keys(unsigned char out[RS2_INPUT_KEY_COUNT]) {
	std::memset(out, 0, RS2_INPUT_KEY_COUNT);
	init_scancode_map();
	SDL_PumpEvents();
	int n = 0;
	const Uint8 *state = SDL_GetKeyboardState(&n);
	if (n > static_cast<int>(SDL_NUM_SCANCODES)) n = SDL_NUM_SCANCODES;
	for (int i = 0; state && i < n; ++i) {
		if (!state[i]) continue;
		const unsigned char dik = g_scan_to_dik[i];
		if (dik) out[dik] = static_cast<unsigned char>(RS2_INPUT_DOWN);
	}
	drain_presses(SDL_KEYDOWN, SDL_KEYUP, [&](const SDL_Event &ev) {
		const unsigned scan = ev.key.keysym.scancode;
		if (ev.key.repeat || scan >= SDL_NUM_SCANCODES || !g_scan_to_dik[scan]) return;
		out[g_scan_to_dik[scan]] = RS2_INPUT_DOWN;
		// The modifier may have been held in the previous frame and
		// released after this keydown, before SDL_GetKeyboardState.
		const auto mods = ev.key.keysym.mod;
		if (mods & KMOD_LCTRL) out[DIK_LCONTROL] = RS2_INPUT_DOWN;
		if (mods & KMOD_RCTRL) out[DIK_RCONTROL] = RS2_INPUT_DOWN;
#if defined(__APPLE__)
		if (mods & KMOD_LGUI) out[DIK_LCONTROL] = RS2_INPUT_DOWN;
		if (mods & KMOD_RGUI) out[DIK_RCONTROL] = RS2_INPUT_DOWN;
#endif
		if (mods & KMOD_LSHIFT) out[DIK_LSHIFT] = RS2_INPUT_DOWN;
		if (mods & KMOD_RSHIFT) out[DIK_RSHIFT] = RS2_INPUT_DOWN;
	});
	rs2_ime_poll();
}

void rs2_input_backend_poll_mouse(unsigned char btn[RS2_INPUT_BTN_COUNT],
                                  long *wheel_delta) {
	std::memset(btn, 0, RS2_INPUT_BTN_COUNT);
	SDL_PumpEvents();
	const Uint32 m = SDL_GetMouseState(nullptr, nullptr);
	if (m & SDL_BUTTON(SDL_BUTTON_LEFT)) {
		btn[0] = static_cast<unsigned char>(RS2_INPUT_DOWN);
	}
	if (m & SDL_BUTTON(SDL_BUTTON_RIGHT)) {
		btn[1] = static_cast<unsigned char>(RS2_INPUT_DOWN);
	}
	if (m & SDL_BUTTON(SDL_BUTTON_MIDDLE)) {
		btn[2] = static_cast<unsigned char>(RS2_INPUT_DOWN);
	}
	if (wheel_delta) *wheel_delta = drain_wheel();
	const auto fit = rs2_window_client();
	if (fit.w && !g_capture) {
		int x, y;
		read_client_cursor(ffp_sdl_window(), &x, &y);
		if (!fit.to_game(x, y)) {
			std::memset(btn, 0, RS2_INPUT_BTN_COUNT);
			if (wheel_delta) *wheel_delta = 0;
		}
	}
	drain_presses(SDL_MOUSEBUTTONDOWN, SDL_MOUSEBUTTONUP, [&](const SDL_Event &ev) {
		int x = ev.button.x, y = ev.button.y;
		if (fit.w && !g_capture && !fit.to_game(x, y)) return;
		switch (ev.button.button) {
		case SDL_BUTTON_LEFT: btn[0] = RS2_INPUT_DOWN; break;
		case SDL_BUTTON_RIGHT: btn[1] = RS2_INPUT_DOWN; break;
		case SDL_BUTTON_MIDDLE: btn[2] = RS2_INPUT_DOWN; break;
		}
	});
	SDL_FlushEvent(SDL_MOUSEMOTION);
}

void rs2_input_backend_get_cursor(int *x, int *y) {
	SDL_Window *win = ffp_sdl_window();
	if (win) {
		SDL_PumpEvents();
		if (g_relative) {
			int dx, dy;
			SDL_GetRelativeMouseState(&dx, &dy);
			g_cur_x += dx;
			g_cur_y += dy;
		} else {
			read_client_cursor(win, &g_cur_x, &g_cur_y);
			const bool inside = rs2_window_client().to_game(g_cur_x, g_cur_y);
			// The game draws its own cursor in the client area.
			SDL_ShowCursor(inside && SDL_GetMouseFocus() == win ? SDL_DISABLE : SDL_ENABLE);
		}
	}
	if (x) *x = g_cur_x;
	if (y) *y = g_cur_y;
}

void rs2_input_backend_set_cursor(int x, int y) {
	g_cur_x = x;
	g_cur_y = y;
	SDL_Window *win = ffp_sdl_window();
	if (win && !g_relative && SDL_GetKeyboardFocus() == win) {
		rs2_window_client().to_window(x, y);
		SDL_WarpMouseInWindow(win, x, y);
	}
}

void rs2_input_backend_capture(bool enabled, int x, int y) {
	if (g_capture == enabled) return;
	g_capture = enabled;
	if (auto *win = ffp_sdl_window()) {
		if (enabled && SDL_GetKeyboardFocus() == win) {
			g_relative = SDL_SetRelativeMouseMode(SDL_TRUE) == 0;
			SDL_GetRelativeMouseState(nullptr, nullptr);
		} else if (g_relative) {
			SDL_SetRelativeMouseMode(SDL_FALSE);
			g_relative = false;
		}
	}
	rs2_input_backend_set_cursor(x, y);
}

#endif  // RS2_HAVE_SDL2
