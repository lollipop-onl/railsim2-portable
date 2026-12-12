// SDL input backend and inactive-wait self-test (#212). Runtime-only: needs
// SDL2 and a video driver. The runtime workflow runs it on Linux under Xvfb. Not a ctest.

#include "rs2_input.h"
#include "rs2_msg.h"
#include "rs2_ime.h"

#include <dinput.h>
#include <SDL.h>

#include <cstdio>
#include <cstring>

namespace {

bool expect(bool ok, const char *label) {
	if (!ok) std::fprintf(stderr, "rs2_input_sdl_test: %s\n", label);
	return ok;
}

void poll_frame() {
	unsigned char keys[RS2_INPUT_KEY_COUNT];
	unsigned char btn[RS2_INPUT_BTN_COUNT];
	long wheel = 0;
	rs2_input_backend_poll_keys(keys);
	rs2_input_backend_poll_mouse(btn, &wheel);
}

int push_unread_input_events(int count) {
	for (int i = 0; i < count; ++i) {
		SDL_Event ev;
		std::memset(&ev, 0, sizeof ev);
		switch (i % 6) {
		case 0: ev.type = SDL_KEYDOWN; break;
		case 1: ev.type = SDL_KEYUP; break;
		case 2:
			ev.type = SDL_TEXTINPUT;
			ev.text.text[0] = 'a';
			break;
		case 3: ev.type = SDL_MOUSEMOTION; break;
		case 4: ev.type = SDL_MOUSEBUTTONDOWN; break;
		default: ev.type = SDL_MOUSEBUTTONUP; break;
		}
		// Queue SDL2 events directly. sdl2-compat forwards SDL_PushEvent
		// through the SDL3 text event ABI, which expects a pointer.
		if (SDL_PeepEvents(&ev, 1, SDL_ADDEVENT, 0, 0) != 1) return i;
	}
	return count;
}

bool has_queued(Uint32 first, Uint32 last) {
	SDL_PumpEvents();
	return SDL_HasEvents(first, last) == SDL_TRUE;
}

bool push_type(Uint32 type) {
	SDL_Event ev;
	std::memset(&ev, 0, sizeof ev);
	ev.type = type;
	return SDL_PushEvent(&ev) == 1;
}

bool push_wheel(Sint32 y, Uint32 direction) {
	SDL_Event ev;
	std::memset(&ev, 0, sizeof ev);
	ev.type = SDL_MOUSEWHEEL;
	ev.wheel.y = y;
#if SDL_VERSION_ATLEAST(2, 0, 18)
	ev.wheel.preciseY = static_cast<float>(y);
#endif
	ev.wheel.direction = direction;
	return SDL_PushEvent(&ev) == 1;
}

bool quit_survives_more_unread_input_than_the_queue_holds() {
	constexpr int kPerFrame = 1024;
	constexpr int kFrames = 96;
	for (int f = 0; f < kFrames; ++f) {
		if (!expect(push_unread_input_events(kPerFrame) == kPerFrame,
		            "SDL queue filled with key/text/mouse events between polls")) {
			return false;
		}
		poll_frame();
	}
	SDL_FlushEvent(SDL_QUIT);
	bool ok = expect(push_type(SDL_QUIT), "SDL_QUIT could not be queued");
	ok = expect(has_queued(SDL_QUIT, SDL_QUIT), "SDL_QUIT is not in the queue") && ok;
	SDL_FlushEvent(SDL_QUIT);
	return ok;
}

bool poll_leaves_quit_and_window_events_for_the_message_pump() {
	SDL_FlushEvents(SDL_FIRSTEVENT, SDL_LASTEVENT);
	bool ok = expect(push_type(SDL_QUIT), "push SDL_QUIT");
	ok = expect(push_type(SDL_WINDOWEVENT), "push SDL_WINDOWEVENT") && ok;
	poll_frame();
	ok = expect(has_queued(SDL_QUIT, SDL_QUIT), "poll removed SDL_QUIT") && ok;
	ok = expect(has_queued(SDL_WINDOWEVENT, SDL_WINDOWEVENT),
	            "poll removed SDL_WINDOWEVENT") && ok;
	SDL_FlushEvents(SDL_FIRSTEVENT, SDL_LASTEVENT);
	return ok;
}

bool poll_discards_key_text_and_mouse_motion_button_events() {
	SDL_FlushEvents(SDL_FIRSTEVENT, SDL_LASTEVENT);
	bool ok = expect(push_unread_input_events(6) == 6, "push input events");
	poll_frame();
	ok = expect(!has_queued(SDL_KEYDOWN, SDL_MOUSEMOTION - 1),
	            "key/text events left queued after poll") && ok;
	ok = expect(!has_queued(SDL_MOUSEMOTION, SDL_MOUSEBUTTONUP),
	            "mouse motion/button events left queued after poll") && ok;
	return ok;
}

bool wheel_notches_sum_at_wheel_delta_with_flipped_inverted() {
	SDL_FlushEvents(SDL_FIRSTEVENT, SDL_LASTEVENT);
	bool ok = expect(push_wheel(1, SDL_MOUSEWHEEL_NORMAL), "push wheel +1");
	ok = expect(push_unread_input_events(6) == 6, "push input events") && ok;
	ok = expect(push_wheel(2, SDL_MOUSEWHEEL_NORMAL), "push wheel +2") && ok;
	ok = expect(push_wheel(1, SDL_MOUSEWHEEL_FLIPPED), "push flipped wheel +1") && ok;

	unsigned char keys[RS2_INPUT_KEY_COUNT];
	unsigned char btn[RS2_INPUT_BTN_COUNT];
	long wheel = 0;
	rs2_input_backend_poll_keys(keys);
	rs2_input_backend_poll_mouse(btn, &wheel);
	ok = expect(wheel == 240, "wheel delta is not (1 + 2 - 1) * 120") && ok;

	rs2_input_backend_poll_mouse(btn, &wheel);
	ok = expect(wheel == 0, "wheel events were counted twice") && ok;
	return ok;
}

bool quit_survives_a_flood_while_the_game_waits_inactive() {
	SDL_FlushEvents(SDL_FIRSTEVENT, SDL_LASTEVENT);
	constexpr int kPerWait = 1024;
	constexpr int kWaits = 96;
	for (int w = 0; w < kWaits; ++w) {
		if (!expect(push_unread_input_events(kPerWait) == kPerWait &&
		                push_wheel(1, SDL_MOUSEWHEEL_NORMAL),
		            "SDL queue filled with input events between inactive waits")) {
			return false;
		}
		rs2_msg_backend_wait();
	}
	bool ok = expect(push_type(SDL_QUIT), "SDL_QUIT could not be queued after waits");
	ok = expect(has_queued(SDL_QUIT, SDL_QUIT), "SDL_QUIT is not in the queue after waits") && ok;
	SDL_FlushEvents(SDL_FIRSTEVENT, SDL_LASTEVENT);
	return ok;
}

bool wheel_scrolled_while_inactive_is_not_summed_on_the_first_active_poll() {
	SDL_FlushEvents(SDL_FIRSTEVENT, SDL_LASTEVENT);
	bool ok = expect(push_wheel(3, SDL_MOUSEWHEEL_NORMAL), "push wheel +3");
	rs2_msg_backend_wait();
	unsigned char btn[RS2_INPUT_BTN_COUNT];
	long wheel = -1;
	rs2_input_backend_poll_mouse(btn, &wheel);
	ok = expect(wheel == 0, "background wheel was summed after the wait") && ok;
	return ok;
}

bool focus_text_input() {
	SDL_FlushEvents(SDL_FIRSTEVENT, SDL_LASTEVENT);
	rs2_ime_start();
	SDL_Event ev{};
	ev.type = SDL_TEXTEDITING;
	std::strcpy(ev.edit.text, "ni");
	rs2_ime_event(ev);
	bool ok = expect(std::strcmp(rs2_ime_composition_utf8(), "ni") == 0, "preedit");
	ev = {};
	ev.type = SDL_TEXTINPUT;
	std::strcpy(ev.text.text, u8"\u65e5");
	rs2_ime_event(ev);
	ok &= expect(rs2_ime_take_commit_cp932() == "\x93\xfa" &&
	             rs2_ime_take_commit_cp932().empty(), "one CP932 commit");
	rs2_ime_stop();
	return ok;
}

bool shortcut(SDL_Scancode scan, Uint16 mods, int key, int ctrl, int shift = 0) {
	SDL_FlushEvents(SDL_FIRSTEVENT, SDL_LASTEVENT);
	SDL_Event ev{};
	ev.type = SDL_KEYDOWN;
	ev.key.keysym.scancode = scan;
	ev.key.keysym.mod = mods;
	if (SDL_PushEvent(&ev) != 1) return false;
	ev.type = SDL_KEYUP;
	ev.key.keysym.mod = 0;
	if (SDL_PushEvent(&ev) != 1) return false;
	unsigned char keys[RS2_INPUT_KEY_COUNT];
	rs2_input_backend_poll_keys(keys);
	bool ok = expect((!key || keys[key]) &&
	                 !!keys[DIK_LCONTROL] == (ctrl == DIK_LCONTROL) &&
	                 !!keys[DIK_RCONTROL] == (ctrl == DIK_RCONTROL) &&
	                 !!keys[DIK_LSHIFT] == (shift == DIK_LSHIFT) &&
	                 !!keys[DIK_RSHIFT] == (shift == DIK_RSHIFT), "shortcut modifiers");
	rs2_input_backend_poll_keys(keys);
	return expect(!keys[key] && !keys[ctrl] && !keys[shift], "released shortcut") && ok;
}

bool shortcut_modifiers() {
	bool ok = shortcut(SDL_SCANCODE_LCTRL, 0, 0, DIK_LCONTROL);
	ok &= shortcut(SDL_SCANCODE_Z, KMOD_RCTRL, DIK_Z, DIK_RCONTROL);
#if defined(__APPLE__)
	ok &= shortcut(SDL_SCANCODE_LGUI, 0, 0, DIK_LCONTROL);
	ok &= shortcut(SDL_SCANCODE_RGUI, 0, 0, DIK_RCONTROL);
	ok &= shortcut(SDL_SCANCODE_S, KMOD_LGUI, DIK_S, DIK_LCONTROL);
	ok &= shortcut(SDL_SCANCODE_F12, KMOD_RGUI | KMOD_LSHIFT, DIK_F12, DIK_RCONTROL, DIK_LSHIFT);
#else
	ok &= shortcut(SDL_SCANCODE_LGUI, 0, 0, 0);
	ok &= shortcut(SDL_SCANCODE_S, KMOD_LGUI, DIK_S, 0);
#endif
	return ok;
}

bool taps_between_frames() {
	SDL_FlushEvents(SDL_FIRSTEVENT, SDL_LASTEVENT);
	SDL_Event ev{};
	ev.type = SDL_KEYDOWN;
	ev.key.keysym.scancode = SDL_SCANCODE_W;
	if (SDL_PushEvent(&ev) != 1) return false;
	ev.type = SDL_KEYUP;
	if (SDL_PushEvent(&ev) != 1) return false;
	ev = {};
	ev.type = SDL_MOUSEBUTTONDOWN;
	ev.button.button = SDL_BUTTON_LEFT;
	if (SDL_PushEvent(&ev) != 1) return false;
	ev.type = SDL_MOUSEBUTTONUP;
	if (SDL_PushEvent(&ev) != 1) return false;
	unsigned char keys[RS2_INPUT_KEY_COUNT], buttons[RS2_INPUT_BTN_COUNT];
	long wheel;
	rs2_input_backend_poll_keys(keys);
	rs2_input_backend_poll_mouse(buttons, &wheel);
	bool ok = expect(keys[DIK_W] && buttons[0], "quick W and left click between frames");
	rs2_input_backend_poll_keys(keys);
	rs2_input_backend_poll_mouse(buttons, &wheel);
	return expect(!keys[DIK_W] && !buttons[0], "release after a short press") && ok;
}

LRESULT CALLBACK close_proc(HWND, UINT message, WPARAM, LPARAM) {
	if (message == WM_CLOSE) PostQuitMessage(0);
	return 0;
}

bool window_messages() {
	SDL_FlushEvents(SDL_FIRSTEVENT, SDL_LASTEVENT);
	rs2_msg_reset();
	WNDCLASSEX wc{};
	wc.cbSize = sizeof(wc);
	wc.lpfnWndProc = close_proc;
	wc.lpszClassName = "rs2_input";
	RegisterClassEx(&wc);
	HWND hwnd = CreateWindowEx(0, wc.lpszClassName, "", 0, 0, 0, 640, 480,
	                           nullptr, nullptr, nullptr, nullptr);
	MSG m;
	if (!hwnd || !PeekMessage(&m, nullptr, 0, 0, PM_REMOVE)) return false;
	for (auto event : {SDL_WINDOWEVENT_FOCUS_LOST, SDL_WINDOWEVENT_FOCUS_GAINED,
	                   SDL_WINDOWEVENT_CLOSE}) {
		SDL_Event e{};
		e.type = SDL_WINDOWEVENT;
		e.window.event = event;
		if (SDL_PushEvent(&e) != 1) return false;
		if (!expect(PeekMessage(&m, nullptr, 0, 0, PM_REMOVE) && m.hwnd == hwnd,
		            "deliver focus and close without a separate SDL_QUIT")) return false;
		if (event == SDL_WINDOWEVENT_CLOSE) {
			if (!expect(m.message == WM_CLOSE, "close button")) return false;
			DispatchMessage(&m);
		} else if (!expect(m.message == WM_ACTIVATEAPP &&
		                   m.wParam == (event == SDL_WINDOWEVENT_FOCUS_GAINED), "focus")) return false;
	}
	return expect(PeekMessage(&m, nullptr, 0, 0, PM_REMOVE) && m.message == WM_QUIT,
	              "normal exit from dispatched WM_CLOSE");
}

}  // namespace

int main() {
	if (SDL_Init(SDL_INIT_VIDEO) != 0) {
		std::fprintf(stderr, "rs2_input_sdl_test: SDL_Init: %s\n", SDL_GetError());
		return 1;
	}
	bool ok = true;
	ok = quit_survives_more_unread_input_than_the_queue_holds() && ok;
	ok = poll_leaves_quit_and_window_events_for_the_message_pump() && ok;
	ok = poll_discards_key_text_and_mouse_motion_button_events() && ok;
	ok = wheel_notches_sum_at_wheel_delta_with_flipped_inverted() && ok;
	ok = quit_survives_a_flood_while_the_game_waits_inactive() && ok;
	ok = wheel_scrolled_while_inactive_is_not_summed_on_the_first_active_poll() && ok;
	ok = focus_text_input() && ok;
	ok = shortcut_modifiers() && ok;
	ok = taps_between_frames() && ok;
	ok = window_messages() && ok;
	SDL_Quit();
	return ok ? 0 : 1;
}
