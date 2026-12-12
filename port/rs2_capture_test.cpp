// Exercise both game loops. The check backend supplies deterministic pixels,
// while the runtime smoke reads the game's actual GL back buffer.
#define RS2_PATH_NO_FOPEN_WRAP 1
#include "stdafx.h"
#include "Capture.h"
#include "CConfigMode.h"
#include "CSaveFile.h"
#include "CVideoMode.h"
#include "rs2_audio.h"
#include "rs2_capture.h"
#include "rs2_input.h"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>

#if RS2_CAPTURE_LIVE
#include <SDL.h>
#endif

INT WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, INT);
extern bool g_HidefCaptureFlag;
extern int g_HidefQuality, g_HidefBufferSize;
extern float g_HidefLeft, g_HidefRight, g_HidefBottom, g_HidefTop;

namespace {

namespace fs = std::filesystem;
fs::path dir;
unsigned step = 0;
bool passed = false;
int simultaneous_frame = 0;

std::vector<unsigned char> bytes(const fs::path &path) {
	std::ifstream in(path, std::ios::binary);
	return {std::istreambuf_iterator<char>(in), {}};
}

unsigned le32(const unsigned char *p) {
	return p[0] | (p[1] << 8) | (p[2] << 16) | (unsigned(p[3]) << 24);
}

bool pattern(Rs2CaptureFrame &frame) {
	if (g_HidefCaptureFlag) {
		// Encode the projected tile origin, plus a ramp within every
		// supersampled pixel. A copied or point-sampled frame will differ.
		const int scale = g_HidefQuality;
		const int left = std::lround((g_HidefLeft + 0.5f) * sv3.width);
		const int bottom = std::lround((g_HidefBottom + 0.5f) * sv3.height);
		if (frame.width != g_HidefBufferSize || frame.height != g_HidefBufferSize ||
		    std::lround((g_HidefRight - g_HidefLeft) * sv3.width * scale) != frame.width ||
		    std::lround((g_HidefTop - g_HidefBottom) * sv3.height * scale) != frame.height)
			return false;
		for (int y = 0; y < frame.height; ++y) {
			auto *p = frame.data.data() + y * frame.pitch();
			for (int x = 0; x < frame.width; ++x) {
				*p++ = left + x / scale;
				*p++ = bottom + y / scale;
				*p++ = x % scale + (y % scale) * scale;
			}
		}
		return true;
	}
	if (!frame.resize(4, 4)) return false;
	for (unsigned i = 0; i < 16; ++i) {
		frame.data[i * 3] = i;
		frame.data[i * 3 + 1] = 0x5a;
		frame.data[i * 3 + 2] = 0xff;
	}
	return true;
}

bool encoders() {
	Rs2CaptureFrame frame;
	if (frame.resize(-1, 2) || frame.resize(100000, 100000) || !pattern(frame)) return false;
	Rs2VideoCapture video;
	int index = 0;
	if (!video.begin(dir.c_str(), true, 1) || !video.append(frame, index) ||
	    !video.append(frame, index) || !video.finish() || index != 2) return false;
	const auto avi = bytes(dir / "Video/00000001.avi");
	// Two 2x2 images, each with two bytes of padding at the end of each row.
	if (avi.size() != 312 || std::memcmp(avi.data(), "RIFF", 4) ||
	    le32(&avi[4]) != avi.size() - 8 || std::memcmp(&avi[8], "AVI ", 4) ||
	    le32(&avi[48]) != 2 || le32(&avi[132]) != 30 || le32(&avi[140]) != 2 ||
	    le32(&avi[176]) != 2 || le32(&avi[180]) != 2 || std::memcmp(&avi[220], "movi00db", 8) ||
	    le32(&avi[228]) != 16 || avi[232] != 2 || avi[235] != 4 || avi[240] != 10 ||
	    std::memcmp(&avi[272], "idx1", 4) || le32(&avi[288]) != 4 || le32(&avi[304]) != 28)
		return false;

	// Rewind cannot overwrite an existing recording.
	index = 0;
	if (!video.begin(dir.c_str(), false, 2) || !video.append(frame, index) ||
	    !video.finish() || index != 2) return false;
	const auto bmp = bytes(dir / "Video/00000001.bmp");
	if (bmp.size() != 58 || le32(&bmp[18]) != 1 || le32(&bmp[22]) != 1 ||
	    bmp[54] != 7 || bmp[55] != 0x5a || bmp[56] != 0xff || bmp[57] != 0) return false;
	const std::vector<unsigned char> keep = {'k','e','e','p'};
	return bytes(dir / "Video/00000000.bmp") == keep && bytes(dir / "Video/00000000.avi") == keep;
}

bool picture_ok(const fs::path &path, int scale = 1, bool stereo = false) {
	const auto bmp = bytes(path);
	if (bmp.size() < 58 || std::memcmp(bmp.data(), "BM", 2) ||
	    le32(&bmp[2]) != bmp.size() || le32(&bmp[10]) != 54 || bmp[28] != 24) return false;
	if (g_HidefCaptureFlag) return false;
#if RS2_CAPTURE_LIVE
	const auto w = le32(&bmp[18]), h = le32(&bmp[22]);
	if (w != sv3.width || h != sv3.height || bmp.size() != 54 + ((3 * w + 3) & ~3u) * h)
		return false;
	Rs2CaptureFrame screen;
	if (!rs2_capture_read(screen) || screen.width != sv3.width || screen.height != sv3.height)
		return false;
	if ((std::memcmp(&bmp[54], screen.data.data(), screen.data.size()) == 0) != (scale == 1))
		return false;
	// Exclude the UI at the edges. A second camera's clear must not
	// erase the first camera's view.
	const unsigned views = stereo ? 2 : 1;
	const unsigned margin_x = stereo ? w / 8 : 0, margin_y = stereo ? h / 4 : 0;
	for (unsigned view = 0; view < views; ++view) {
		std::set<unsigned> colors;
		const unsigned left = view * w / views;
		for (unsigned y = margin_y; y < h - margin_y && colors.size() <= 128; ++y) {
			for (unsigned x = margin_x; x < w / views - margin_x; ++x) {
				const auto *p = &bmp[54 + y * screen.pitch() + (left + x) * 3];
				colors.insert(p[0] | (p[1] << 8) | (p[2] << 16));
			}
		}
		if (colors.size() <= 128) return false;
	}
	return true;
#else
	(void)stereo;
	if (scale > 1) {
		const int pitch = (sv3.width * 3 + 3) & ~3;
		if (le32(&bmp[18]) != sv3.width || le32(&bmp[22]) != sv3.height ||
		    bmp.size() != 54 + pitch * sv3.height) return false;
		for (int y = 0; y < sv3.height; ++y) {
			const auto *p = &bmp[54 + y * pitch];
			for (int x = 0; x < sv3.width; ++x) {
				if (*p++ != (x & 255) || *p++ != (y & 255) ||
				    *p++ != (scale * scale - 1) / 2) return false;
			}
		}
		return true;
	}
	return le32(&bmp[18]) == 4 && le32(&bmp[22]) == 4 &&
	       bmp.size() == 102 && bmp[54] == 0 && bmp[56] == 255 && bmp[99] == 15;
#endif
}

bool quality(int setting, int scale) {
	char config[160];
	std::snprintf(config, sizeof(config), "VideoMode{PictureQuality = %d; "
	              "ExceptPause = yes; OnlyPhotoMode = yes;}", setting);
	g_ConfigVersion = 2.03f;
	return g_VideoMode->LoadInterfaceSetting(config) &&
	       g_VideoMode->GetPictureQuality() == scale;
}

bool key(int dik, bool command = false, bool shift = false) {
#if RS2_CAPTURE_LIVE
	if (!dik) return true;
	SDL_Event ev{};
	ev.type = SDL_KEYDOWN;
	ev.key.state = SDL_PRESSED;
	ev.key.keysym.scancode = dik == DIK_F11 ? SDL_SCANCODE_F11 : SDL_SCANCODE_F12;
#if defined(__APPLE__)
	if (command) ev.key.keysym.mod |= KMOD_LGUI;
#else
	if (command) ev.key.keysym.mod |= KMOD_LCTRL;
#endif
	if (shift) ev.key.keysym.mod |= KMOD_LSHIFT;
	if (SDL_PushEvent(&ev) != 1) return false;
	ev.type = SDL_KEYUP;
	ev.key.state = SDL_RELEASED;
	return SDL_PushEvent(&ev) == 1;
#else
	rs2_input_stub_set_key(DIK_F11, dik == DIK_F11);
	rs2_input_stub_set_key(DIK_F12, dik == DIK_F12);
	rs2_input_stub_set_key(DIK_LCONTROL, command);
	rs2_input_stub_set_key(DIK_LSHIFT, shift);
	return true;
#endif
}

bool capture_step() {
	switch (++step) {
	case 1:
		return g_PictureCount == 1 && g_VideoFrame == 2 && quality(-1, 4) &&
		       quality(4, 4) && quality(0, 1) && key(DIK_F12);
	case 2:
		return g_PictureCount == 2 && picture_ok(dir / "Picture/00000001.bmp") && key(0);
	case 3:
		return quality(1, 2) && key(DIK_F12);
	case 4:
		return picture_ok(dir / "Picture/00000002.bmp", 2) && key(0);
	case 5:
		return quality(2, 4) && key(DIK_F12);
	case 6:
		return picture_ok(dir / "Picture/00000003.bmp", 4) && key(0);
	case 7:
		g_ConfigMode->SetStereo(1);
		return quality(3, 8) && key(DIK_F12);
	case 8:
		g_ConfigMode->SetStereo(0);
		return picture_ok(dir / "Picture/00000004.bmp", 1, true) && key(0);
	case 9:
		return key(DIK_F12, true);
	case 10:
		return g_VideoState && g_VideoFrame == 2 && key(0);
	case 11:
		// The default options exclude paused and non-photo frames.
		VideoCapture(1 | 2 | 4, nullptr);
		return g_VideoFrame == 2 && key(DIK_F11, false, true);
	case 12:
		return g_VideoState && key(0);
	case 13:
		simultaneous_frame = g_VideoFrame;
		return g_VideoFrame >= 3 && key(DIK_F12);
	case 14: {
		char filename[24];
		std::snprintf(filename, sizeof(filename), "Video/%08d.bmp", simultaneous_frame);
		return g_VideoFrame == simultaneous_frame + 1 && picture_ok(dir / filename) &&
		       picture_ok(dir / "Picture/00000005.bmp", 8) && key(0);
	}
	case 15:
		return key(DIK_F12, true, true);
	case 16:
		if (g_VideoState || !key(0)) return false;
		g_VideoMode->Enter();
		return true;
	case 17:
		return key(DIK_F12);
	case 18:
		passed = g_PictureCount == 7 && picture_ok(dir / "Picture/00000006.bmp") &&
		         bytes(dir / "Picture/00000000.bmp") == std::vector<unsigned char>({'k','e','e','p'});
		PostQuitMessage(0);
		return passed;
	default:
		return false;
	}
}

void observe(UINT count) {
	if (count == 1) rs2_audio_close();
	if (count > 150) { PostQuitMessage(0); return; }
	if (!g_SaveFile || !g_VideoMode || std::strcmp(g_SaveFile->GetFileName(), "Sample.rs2")) return;
	if (!capture_step()) {
		std::fprintf(stderr, "capture step %u failed: pictures=%d frames=%d recording=%d\n",
		             step, g_PictureCount, g_VideoFrame, g_VideoState);
		PostQuitMessage(0);
	}
}

}  // namespace

int main(int argc, char **argv) {
	if (argc != 2) return 2;
	char app[] = "test", opt[] = "-win";
	char *options[] = {app, opt, nullptr};
	rs2_set_args(2, options);
	dir = fs::absolute(argv[1]);
	if (rs2_chdir(dir.c_str()) != 0) return 2;
	if (!encoders()) {
		std::fprintf(stderr, "BMP or AVI encoding failed\n");
		return 1;
	}
#if !RS2_CAPTURE_LIVE
	rs2_capture_set_reader(pattern);
#endif
	rs2_set_module_filename((dir / "RailSim2.exe").c_str());
	rs2_d3d8_set_present_hook(observe);
	char args[] = "";
	const int result = WinMain(nullptr, nullptr, args, SW_SHOW);
	return result == 0 && passed ? 0 : 1;
}
