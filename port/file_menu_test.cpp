// Exercise the real file commands and confirmation dialogs on a disposable copy.
#define RS2_PATH_NO_FOPEN_WRAP 1
#include "stdafx.h"
#include "CCursor.h"
#include "CFileMode.h"
#include "CSaveFile.h"
#include "CScene.h"
#include "CSimpleDialog.h"
#include "CTrainGroup.h"
#include "rs2_input.h"

#include <filesystem>
#include <fstream>

INT WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, INT);

namespace {
std::string scenario;
bool ran, passed;

bool current(const char *name) {
	return g_Scene && g_SaveFile && !std::strcmp(g_SaveFile->GetFileName(), name);
}

bool command(char *name, int index, bool yes) {
	CListElement row(1, name, nullptr);
	auto *menu = g_FileMode->Dispatch(CMD_FILE, reinterpret_cast<DWORD>(&row));
	menu->Popup(20, 20);
	rs2_input_stub_set_cursor(36, 20 + TILE_UNIT * (index + 1));
	g_Cursor.ScanInput();
	svi.btnOld[DIM_LEFT] = 0x80;
	svi.btn[DIM_LEFT] = 0;
	const int hit = CPopMenu::ScanInputAll();
	svi.btnOld[DIM_LEFT] = 0;
	auto *dialog = dynamic_cast<CYesNoDialog *>(g_ModalDialog);
	if (hit != 1 || !dialog) return false;
	const int key = yes ? DIK_Y : DIK_N;
	svi.keyOld[key] = 0x80;
	svi.key[key] = 0;
	dialog->ScanInputWindow();
	ProcessCommonDialog();
	g_FileMode->ModalFuncInterface();
	svi.keyOld[key] = 0;
	return true;
}

bool rename_row(char *name, std::string replacement) {
	CFileListView view;
	CListElement row(1, name, &view);
	if (!view.ConfirmRename(&row, replacement)) return false;
	view.EndRename(&row);
	return true;
}

bool exercise() {
	if (scenario == "startup") return current("") && g_SaveFile->GetTrainGroup();
	if (!current("Sample.rs2")) return false;
	g_FileMode->EnterInterface();
	if (scenario == "menu") {
		char other[] = "Other.rs2", renamed[] = "Renamed.rs2", saved[] = "Saved.rs2";
		if (!rename_row(other, "Renamed") || !current("Sample.rs2")) return false;
		if (!command(renamed, 0, true) || !current(renamed)) return false;
		g_FileMode->SaveFile(saved);
		if (!current(saved) || !command(renamed, 1, false) || !current(saved)) return false;
		if (!command(renamed, 1, true) || !current(renamed)) return false;
		if (!command(saved, 2, true) || !current(renamed)) return false;
		if (!command(renamed, 2, true) || !current("")) return false;
		char quoted[] = "bad\"name.rs2";
		g_FileMode->SaveFile(quoted);
		return current("") && g_ModalDialog;
	}
	char broken[] = "Broken.rs2";
	char edited[] = "unsaved edit";
	if (scenario == "undo") g_FileMode->PushUndo();
	g_SaveFile->GetTrainGroup()->SetName(edited);
	if (scenario == "undo") {
		std::ofstream("Undo/Undo00.rs2") << "DatafileHeader{";
		g_FileMode->LoadUndo();
	} else if (!command(broken, 0, true)) return false;
	if (!g_ModalDialog) return false;
	return current("Sample.rs2") && g_SaveFile->GetTrainGroup() &&
	       !std::strcmp(g_SaveFile->GetTrainGroup()->GetName(), edited);
}

void observe(UINT count) {
	if (ran || count > 150) {
		PostQuitMessage(0);
		return;
	}
	if (!g_SaveFile || !g_Scene) return;
	ran = true;
	passed = exercise();
	if (!passed) std::fprintf(stderr, "file menu failed in %s\n", scenario.c_str());
}
}  // namespace

int main(int argc, char **argv) {
	if (argc != 3) return 2;
	scenario = argv[2];
	const auto dir = std::filesystem::absolute(argv[1]);
	if (rs2_chdir(dir.c_str())) return 2;
	rs2_set_module_filename((dir / "RailSim2.exe").c_str());
	rs2_d3d8_set_present_hook(observe);
	char args[] = "";
	return WinMain(nullptr, nullptr, args, SW_SHOW) == 0 && passed ? 0 : 1;
}
