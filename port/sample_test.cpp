// Run the real game on a disposable distribution. Opening also calls Present,
// so count only frames with a loaded Sample, and compare actual car positions.
#define RS2_PATH_NO_FOPEN_WRAP 1
#include "stdafx.h"
#include "CSaveFile.h"
#include "CScene.h"
#include "CTrain.h"
#include "CTrainGroup.h"
#include "CTrainGroupTemplate.h"
#include "CRailwayPluginSet.h"
#include "CWindowCtrl.h"
#include "CFileMode.h"
#include "CConfigMode.h"
#include "path.h"

#include <cmath>
#include <filesystem>

#if RS2_SAMPLE_GL
#include <SDL.h>
#include <png.h>
#if defined(__APPLE__)
#define GL_SILENCE_DEPRECATION 1
#include <OpenGL/gl3.h>
#else
#define GL_GLEXT_PROTOTYPES 1
#include <GL/glcorearb.h>
#endif
#endif

INT WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, INT);

namespace {
unsigned frames;
VEC3 initial[5];
double start_time;
bool passed;
bool reload;
// The second byte of the first character is 0x5c, a backslash in ASCII.
constexpr char saved[] = "\x83\x5c\x83\x89.rs2";
char new_name[] = "\x8e\x8e\x8c\xb1\x93\xc1\x8b\x7d";

#if RS2_SAMPLE_GL
bool exercise_window() {
	static bool shadow;
	if (frames == 1) {
		shadow = g_ConfigMode->GetShadow();
		SDL_SetWindowSize(SDL_GL_GetCurrentWindow(), 900, 540);
	}
	if (frames == 2 || frames == 5) {
		SDL_Event key{};
		key.type = SDL_KEYDOWN;
		key.key.keysym.scancode = SDL_SCANCODE_S;
#if defined(__APPLE__)
		key.key.keysym.mod = KMOD_LGUI;
#else
		key.key.keysym.mod = KMOD_LCTRL;
#endif
		if (SDL_PushEvent(&key) != 1) return false;
		key.type = SDL_KEYUP;
		return SDL_PushEvent(&key) == 1;
	}
	if (frames == 4) return !!g_ConfigMode->GetShadow() != shadow;
	if (frames == 7) {
		int w, h;
		SDL_GetWindowSize(SDL_GL_GetCurrentWindow(), &w, &h);
		std::fprintf(stderr, "sample: window=%dx%d target=%dx%d shadow shortcut=%d\n",
		             w, h, sv3.width, sv3.height, !!g_ConfigMode->GetShadow() == shadow);
		return w == 900 && h == 540 && sv3.width == 640 && sv3.height == 480 &&
		       !!g_ConfigMode->GetShadow() == shadow;
	}
	return true;
}

bool snapshot(const char *path) {
	const int w = sv3.width, h = sv3.height;
	if (w < 1 || h < 1) return false;
	std::vector<unsigned char> rgb(w * h * 3);
	glPixelStorei(GL_PACK_ALIGNMENT, 1);
	glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, rgb.data());
	const GLenum error = glGetError();
	png_image image{};
	image.version = PNG_IMAGE_VERSION;
	image.width = w;
	image.height = h;
	image.format = PNG_FORMAT_RGB;
	if (!png_image_write_to_file(&image, path, 0, rgb.data(), -3 * w, nullptr)) return false;
	std::set<unsigned> colors;
	for (size_t p = 0; p < rgb.size(); p += 3)
		colors.insert((rgb[p] << 16) | (rgb[p+1] << 8) | rgb[p+2]);
	std::fprintf(stderr, "sample: %s %dx%d colors=%zu GL error=%x\n", path, w, h, colors.size(), error);
	return error == GL_NO_ERROR && colors.size() > 64;
}
#endif

bool preset_files() {
	// Both editor dialogs accept a name ending in the CP932 pair 0x83 0x5c.
	std::string name = "\x83\x89\x83\x5c";
	if (!reload) {
		std::string original = "\x83\x5c\x83\x89";
		AddRailwayPluginSet(original, false);
		if (FindRailwayPluginSet(original) == g_RailwayPluginSetList.end()) return false;
		const auto sets = g_RailwayPluginSetList.size();
		AddRailwayPluginSet(original, true);
		auto railway = FindRailwayPluginSet(original);
		if (g_RailwayPluginSetList.size() != sets || railway == g_RailwayPluginSetList.end() ||
		    !railway->Rename(name)) return false;
		const auto count = g_TrainGroupTemplateList.size();
		g_TrainGroup = g_SaveFile->GetTrainGroup();
		AddTrainGroupTemplate();
		return g_TrainGroupTemplateList.size() == count + 1 &&
		       g_TrainGroupTemplateList.back().Rename(name);
	}
	auto railway = FindRailwayPluginSet(name);
	auto train = FindTrainGroupTemplate(name);
	if (railway == g_RailwayPluginSetList.end() || train == g_TrainGroupTemplateList.end() ||
	    !railway->LoadAndGet() || !train->LoadAndGet()) return false;
	return railway->GetNameRef() == name && railway->DeleteFromDisk() && train->DeleteFromDisk();
}

bool edited_name() {
	for (auto *g = g_SaveFile->GetTrainGroup(); g; g = g->Next())
		if (std::strcmp(g->GetName(), new_name) == 0) return true;
	return false;
}

bool edit_layout() {
	g_FileMode->PushUndo();
	g_Scene->ScanInputRailWay(2, VEC3(90, 130, 0), VEC3(550, 362, 0), true);
	g_Scene->ScanInputRailWay(3, V3ZERO, V3ZERO, true);
	if (!g_Scene->SetSpeedLimit(65)) return false;
	g_SaveFile->GetTrainGroup()->SetName(new_name);
	g_FileMode->LoadUndo();
	if (edited_name() || std::strcmp(g_SaveFile->GetFileName(), "Sample.rs2")) return false;
	g_FileMode->LoadRedo();
	if (!edited_name() || std::strcmp(g_SaveFile->GetFileName(), "Sample.rs2")) return false;
	return g_SaveFile->Save(saved, "Layout", true, true) == 0;
}

void observe(UINT count) {
	if (count > 150) {
		std::fprintf(stderr, "sample: timed out waiting for %s, layout=%s modal=%d\n",
		             reload ? "saved layout" : "Sample.rs2",
		             !g_SaveFile ? "missing" : !*g_SaveFile->GetFileName() ? "untitled" : "other",
		             !!g_ModalDialog);
		PostQuitMessage(0);
		return;
	}
	if (!g_SaveFile || std::strcmp(g_SaveFile->GetFileName(), reload ? saved : "Sample.rs2")) return;
	unsigned placed = 0;
	for (auto *g = g_SaveFile->GetTrainGroup(); g; g = g->Next())
		if (g->IsSet()) ++placed;
	if (placed != 5) { std::fprintf(stderr, "sample: placed=%u\n", placed); PostQuitMessage(0); return; }
	if (!frames) start_time = g_SaveFile->GetAbsTime();
	unsigned index = 0, moved = 0;
	for (auto *g = g_SaveFile->GetTrainGroup(); g; g = g->Next()) {
		if (!g->IsSet()) continue;
		const auto cars = g->GetTrainByVector();
		if (cars.empty()) {
			std::fprintf(stderr, "sample: empty train group %u\n", index);
			PostQuitMessage(0);
			return;
		}
		const auto pos = cars.front()->GetPos();
		if (!frames) initial[index] = pos;
		const float distance = V3Len(&(pos - initial[index++]));
		if (!std::isfinite(distance)) {
			std::fprintf(stderr, "sample: invalid position in group %u\n", index);
			PostQuitMessage(0);
			return;
		}
		if (distance > 0.01f) ++moved;
	}
	++frames;
#if RS2_SAMPLE_GL
	if (!std::getenv("RS2_NULL_DEVICE") && !exercise_window()) {
		std::fprintf(stderr, "sample: resize or shadow shortcut failed at frame %u\n", frames);
		PostQuitMessage(0);
		return;
	}
	if (frames == 8 && !std::getenv("RS2_NULL_DEVICE")) {
		if (!snapshot("sample.png")) { PostQuitMessage(0); return; }
		// Focus the real camera on a car in the current scene for a second view.
		for (auto *g = g_SaveFile->GetTrainGroup(); g; g = g->Next()) {
			for (auto *car : g->GetTrainByVector()) {
				if (car->GetScene() != g_Scene) continue;
				const auto direction = car->GetDir();
				auto *camera = g_Scene->GetCamera();
				camera->ResetCamera(std::atan2(direction.z, direction.x) + 0.65f, 0.22f, 0, 27);
				camera->SetFocus(car->GetPos());
				return;
			}
		}
		std::fprintf(stderr, "sample: no train in the current scene\n");
		PostQuitMessage(0);
		return;
	}
#endif
	if (frames == 12) {
		const double elapsed = (g_SaveFile->GetAbsTime() - start_time) * 86400;
		std::fprintf(stderr, "sample: placed=%u frames=%u moved=%u seconds=%f\n", placed, frames, moved, elapsed);
		passed = moved == placed && elapsed > 0 && !g_ModalDialog;
		if (g_ModalDialog) std::fprintf(stderr, "sample: blocked by modal dialog\n");
#if RS2_SAMPLE_GL
		if (!std::getenv("RS2_NULL_DEVICE")) passed = snapshot("train.png") && passed;
#endif
		if (passed && reload) {
			passed = edited_name() && g_SaveFile->Save("Verify.rs2", "Undo", true, false) == 0;
			if (!passed) std::fprintf(stderr, "sample: failed to recover layout edits\n");
		} else if (passed) {
			passed = edit_layout();
			if (!passed) std::fprintf(stderr, "sample: edit, undo, redo or save failed\n");
		}
		if (passed && std::getenv("RS2_TEST_PRESETS") && !preset_files()) {
			std::fprintf(stderr, "sample: failed to edit or reload plugin presets\n");
			passed = false;
		}
		PostQuitMessage(0);
	}
}
}  // namespace

int main(int argc, char **argv) {
	char app[] = "sample", opt[] = "-win";
	char *options[] = {app, opt, nullptr};
	rs2_set_args(2, options);
	if (argc != 2 && argc != 3) return 2;
	reload = argc == 3;
	const auto dir = std::filesystem::absolute(argv[1]);
	if (rs2_chdir(dir.c_str()) != 0) return 2;
	rs2_set_module_filename((dir / "RailSim2.exe").c_str());
	rs2_d3d8_set_present_hook(observe);
	char args[] = "";
	const int result = WinMain(nullptr, nullptr, args, SW_SHOW);
	return result == 0 && passed ? 0 : 1;
}
