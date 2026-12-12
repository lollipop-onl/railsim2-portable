// Run the real game without a sample layout. Use the same build and placement
// entry points as the editor, then let the normal game loop advance both cars.
#define RS2_PATH_NO_FOPEN_WRAP 1
#include "stdafx.h"
#include "CRailBuilder.h"
#include "CRailPlugin.h"
#include "CSaveFile.h"
#include "CScene.h"
#include "CTiePlugin.h"
#include "CTrain.h"
#include "CTrainGroup.h"
#include "CTrainPlugin.h"
#include "CTrainViewMode.h"
#include "CWindowCtrl.h"
#include "path.h"
#include "rs2_input.h"

#include <cmath>
#include <filesystem>

INT WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, INT);
void PushUndoStack();

namespace {

constexpr char layout[] = "Built.rs2";
bool reload = false, passed = false;
unsigned frames = 0;
VEC3 initial[2];
double start_time = 0;

bool build() {
	if (*g_SaveFile->GetFileName() || g_SaveFile->GetGroupNum() != 1 ||
	    g_SaveFile->GetSceneNum() != 1 || g_TrainGroup->GetTrainNum() || g_TrainGroup->IsSet())
		return false;
	auto *rail = g_RailPluginList->FindPlugin("Default_JR_Narrow");
	auto *tie = g_TiePluginList->FindPlugin("Default_JRN_BallastPC");
	auto *car = g_TrainPluginList->FindPlugin("Aizentranza01");
	if (!rail || !tie || !car) return false;

	PushUndoStack();
	CRailBuilder::ResetDirSum();
	CRailBuilder::SetTrack(0, 1, 4, true);
	rail->ResetMapTemp();
	tie->ResetMapTemp();
	CRailBuilder start(VEC3(-300, 0, 0), nullptr);
	new CRailBuilder(VEC3(300, 0, 0), &start);  // Owned by the first builder.
	CRailConnectorLink a, b;
	start.BuildRail(a, b, rail, tie, nullptr);
	if (g_SingleTrackSegment->size() != 1) return false;
	g_Scene->BuildLine(nullptr, nullptr, nullptr);
	g_Scene->Dump();
	auto *track = g_SingleTrackSegment->front();
	if (std::fabs(track->GetSegLen() - 600) > 0.01f) return false;

	g_TrainGroup->AddTrain(car, false);
	g_TrainGroup->AddTrain(car, true);
	CRailLinkTemp location;
	location.m_Link = track;
	location.m_Side = 0;
	location.m_SumLen = 300;
	return g_TrainGroup->Set(&location, 1);  // Place and drive forward.
}

bool drive() {
	// check sends one key press at a time through the real train view.
	// Runtime's null device has no SDL input. It exercises automatic driving.
	const float speed = g_TrainGroup->GetTargetSpeed();
	if (RS2_HAVE_SDL2 || reload) return speed > 0;
	static float initial_speed;
	switch (frames) {
	case 0:
		initial_speed = speed;
		rs2_input_stub_set_key(DIK_LEFT, true);
		return speed > 0;
	case 1:
		rs2_input_stub_set_key(DIK_LEFT, false);
		return speed == initial_speed - 1;
	case 2:
		rs2_input_stub_set_key(DIK_RIGHT, true);
		break;
	case 3:
		rs2_input_stub_set_key(DIK_RIGHT, false);
		return speed == initial_speed;
	case 4:
	case 6:
		rs2_input_stub_set_key(DIK_BACK, true);
		break;
	case 5:
	case 7:
		rs2_input_stub_set_key(DIK_BACK, false);
		return speed == (frames == 5 ? -initial_speed : initial_speed);
	}
	return true;
}

bool simulate() {
	if (!frames) {
		if (reload ? std::strcmp(g_SaveFile->GetFileName(), layout) != 0 : !build()) return false;
		g_TrainViewMode->Enter();
		start_time = g_SaveFile->GetAbsTime();
	}
	const auto cars = g_TrainGroup->GetTrainByVector();
	if (g_ModalDialog || !g_TrainGroup->IsSet() || cars.size() != 2 || !drive()) return false;
	for (unsigned i = 0; i < 2; ++i) {
		if (cars[i]->GetScene() != g_Scene) return false;
		const auto pos = cars[i]->GetPos();
		if (!frames) initial[i] = pos;
		const auto offset = pos - initial[i];
		if (!std::isfinite(pos.x) || !std::isfinite(pos.y) || !std::isfinite(pos.z) ||
		    std::fabs(pos.z) > 0.01f || std::fabs(pos.x) > 300) return false;
		if (frames == 30 && std::fabs(offset.x) < 0.05f) return false;
	}
	if (++frames == 31) {
		const double seconds = (g_SaveFile->GetAbsTime() - start_time) * 86400;
		std::fprintf(stderr, "layout: cars=2 seconds=%.3f x=%.3f to %.3f\n",
		             seconds, initial[0].x, cars[0]->GetPos().x);
		if (seconds <= 0 || (!reload && g_SaveFile->Save(layout, "Layout", true, true))) return false;
		passed = true;
		PostQuitMessage(0);
	}
	return true;
}

void observe(UINT count) {
	if (count <= 150 && !frames && (!g_SaveFile || !g_Scene || !g_TrainGroup)) return;
	if (count <= 150 && g_SaveFile && g_Scene && g_TrainGroup && simulate()) return;
	std::fprintf(stderr, "layout: failed at frame %u, modal=%d target=%.1f\n", frames,
	             !!g_ModalDialog, g_TrainGroup ? g_TrainGroup->GetTargetSpeed() : 0);
	PostQuitMessage(0);
}

}  // namespace

int main(int argc, char **argv) {
	if (argc != 2 && argc != 3) return 2;
	reload = argc == 3;
	char app[] = "test", opt[] = "-win";
	char *options[] = {app, opt, nullptr};
	rs2_set_args(2, options);
	const auto dir = std::filesystem::absolute(argv[1]);
	if (rs2_chdir(dir.c_str()) != 0) return 2;
	rs2_set_module_filename((dir / "RailSim2.exe").c_str());
	rs2_d3d8_set_present_hook(observe);
	char args[] = "";
	const int result = WinMain(nullptr, nullptr, args, SW_SHOW);
	return result == 0 && passed ? 0 : 1;
}
