// No-SDL / no-GL FFP window self-test (#116).
// Does not create an SDL window.

#include "ffp_window.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>

namespace {

bool expect(bool ok, const char *label) {
	if (!ok) std::fprintf(stderr, "self-test: %s\n", label);
	return ok;
}

bool no_sdl_gl_create_fails() {
	Rs2FfpWindowHandle w = reinterpret_cast<Rs2FfpWindowHandle>(0x1);
	if (!expect(!rs2_ffp_window_create(640, 480, "test", &w) && w == nullptr,
	            "create both flags off"))
		return false;

	w = reinterpret_cast<Rs2FfpWindowHandle>(0x1);
	if (!expect(!rs2_ffp_window_create(0, 480, "test", &w) && w == nullptr,
	            "create zero width"))
		return false;

	w = reinterpret_cast<Rs2FfpWindowHandle>(0x1);
	if (!expect(!rs2_ffp_window_create(640, -1, nullptr, &w) && w == nullptr,
	            "create negative height"))
		return false;

	if (!expect(!rs2_ffp_window_create(640, 480, "test", nullptr),
	            "create null out"))
		return false;

	return true;
}

bool no_sdl_gl_present_destroy_fail() {
	if (!expect(!rs2_ffp_window_present(nullptr), "present null")) return false;
	if (!expect(!rs2_ffp_window_destroy(nullptr), "destroy null")) return false;

	Rs2FfpWindowHandle w = nullptr;
	if (!expect(!rs2_ffp_window_create(800, 600, nullptr, &w) && w == nullptr,
	            "create default title still fails"))
		return false;
	if (!expect(!rs2_ffp_window_present(w), "present after failed create"))
		return false;
	if (!expect(!rs2_ffp_window_destroy(w), "destroy after failed create"))
		return false;
	if (!expect(rs2_ffp_window_current() == nullptr, "current stays null"))
		return false;
	if (!expect(rs2_ffp_window_sdl_native() == nullptr, "native sdl null"))
		return false;

	return true;
}

bool input_tracks_image() {
	auto wide = rs2_window_fit(640, 480, 1920, 1080);
	if (!expect(wide.x == 240 && wide.y == 0 && wide.w == 1440 && wide.h == 1080,
	            "center a 4:3 game on a 16:9 screen")) return false;
	int x = 239, y = 50;
	if (!expect(!wide.to_game(x, y) && x < 0, "left bar is not a click at x=0")) return false;
	x = 1680;
	if (!expect(!wide.to_game(x, y) && x == 640, "right bar outside")) return false;
	for (int i : {0, 1, 100, 319, 479, 639}) {
		x = i;
		y = i / 2;
		wide.to_window(x, y);
		if (!expect(wide.to_game(x, y) && x == i && y == i / 2,
		            "warp back to the same logical pixel")) return false;
	}
	auto tall = rs2_window_fit(640, 480, 320, 640);
	x = 160;
	y = 320;
	if (!expect(tall.y == 200 && tall.to_game(x, y) && x == 320 && y == 240,
	            "shrink the game into a tall client")) return false;
	return expect(!rs2_window_fit(640, 480, 0, 0).to_game(x, y), "minimized");
}

int self_test() {
	if (!input_tracks_image()) return 1;
	if (!no_sdl_gl_create_fails()) return 1;
	if (!no_sdl_gl_present_destroy_fail()) return 1;
	return 0;
}

}  // namespace

int main(int argc, char **argv) {
	if (argc == 2 && std::strcmp(argv[1], "--self-test") == 0) return self_test();
	std::fprintf(stderr, "usage: %s --self-test\n", argv[0]);
	return 2;
}
