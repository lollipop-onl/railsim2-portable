// The real edit control receives CP932 bytes only after text is committed.
#include "headers.h"
#include "input.h"
#include "editbox.h"
#include "rs2_ime.h"
#include "rs2_input.h"

#include <cstdio>

namespace {

bool text(CEditBox &edit, const char *expected, const char *why) {
	std::string got;
	edit.GetText(got);
	if (got == expected) return true;
	std::fprintf(stderr, "edit: %s (got %zu bytes)\n", why, got.size());
	return false;
}

int press(CEditBox &edit, int key) {
	rs2_input_stub_set_key(key, 1);
	ScanInputDevice();
	int result = edit.ScanInput();
	rs2_input_stub_set_key(key, 0);
	ScanInputDevice();
	return result;
}

void shortcut(CEditBox &edit, int key) {
	rs2_input_stub_set_key(DIK_LCONTROL, 1);
	press(edit, key);
	rs2_input_stub_set_key(DIK_LCONTROL, 0);
	ScanInputDevice();
}

}  // namespace

int main() {
	rs2_input_backend_reset();
	CEditBox edit;
	edit.Create(0, 0, 100, 6, "Old");
	rs2_ime_stub_commit("\xf0\x9f\x9a\x83");
	edit.ScanInput();
	bool ok = text(edit, "Old", "unrepresentable train emoji keeps selection");
	rs2_ime_stub_set_composition("ni");
	edit.ScanInput();
	ok &= edit.IsComp() && text(edit, "Old", "composition is not saved");
	rs2_ime_stub_commit(u8"\u65e5\u672c");
	ok &= press(edit, DIK_RETURN) == EDIT_PROC;
	ok &= text(edit, "\x93\xfa\x96\x7b", "IME Return commits without finishing the edit");
	rs2_ime_stub_commit("X");
	rs2_ime_stub_commit("2");
	edit.ScanInput();
	ok &= text(edit, "\x93\xfa\x96\x7bX2", "multiple commits without a physical key");
	press(edit, DIK_LEFT);
	press(edit, DIK_BACK);
	ok &= text(edit, "\x93\xfa\x96\x7b" "2", "backspace leaves suffix");
	rs2_ime_stub_commit(u8"\u8a9e");
	edit.ScanInput();
	ok &= text(edit, "\x93\xfa\x96\x7b" "2", "one byte left cannot split a two-byte character");
	press(edit, DIK_BACK);
	ok &= text(edit, "\x93\xfa" "2", "erase a complete CP932 character");
	press(edit, DIK_LEFT);
	press(edit, DIK_DELETE);
	ok &= text(edit, "2", "forward delete spans two CP932 bytes");
	rs2_ime_stub_set_composition("a");
	edit.ScanInput();
	rs2_ime_stub_set_composition("");
	ok &= press(edit, DIK_ESCAPE) == EDIT_PROC && text(edit, "2", "cancel preedit");
	ok &= press(edit, DIK_RETURN) == EDIT_OK;
	rs2_ime_stub_commit("lost");
	CEditBox other;
	other.Create(0, 0, 100, 10, "new");
	edit.Release();
	other.ScanInput();
	ok &= text(other, "new", "no stale commits after moving focus");
	rs2_ime_stub_commit("B");
	other.ScanInput();
	ok &= text(other, "B", "old editor cannot clear new focus");
	const char *name = "\x93\xfa\x96\x7b";
	edit.Create(0, 0, 100, 6, name);
	shortcut(edit, DIK_C);
	ok &= text(edit, name, "copy preserves text") && rs2_clipboard_paste() == name;
	shortcut(edit, DIK_X);
	ok &= text(edit, "", "cut after successful copy");
	other.Create(0, 0, 100, 4, "AB");
	press(other, DIK_LEFT);
	shortcut(other, DIK_V);
	ok &= text(other, "A\x93\xfa" "B", "paste fits one CP932 character before suffix");
	shortcut(other, DIK_A);
	shortcut(other, DIK_V);
	ok &= text(other, name, "paste replaces selection");
	ok &= rs2_clipboard_copy("a\tb\r\nignored") && rs2_clipboard_paste() == "a b";
	edit.Create(0, 0, 100, 6, "\x81");
	shortcut(edit, DIK_X);
	ok &= text(edit, "\x81", "failed copy cannot erase selection") && rs2_clipboard_paste() == "a b";
	return ok ? 0 : 1;
}
