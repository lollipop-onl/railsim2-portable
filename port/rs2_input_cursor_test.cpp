// Exercise CCursor and ScanInputDevice with the injected check backend.
#include "stdafx.h"
#include "CCursor.h"
#include "rs2_input.h"

#include <cstdio>

namespace {

bool expect(bool ok, const char *label) {
	if (!ok) std::fprintf(stderr, "cursor: %s\n", label);
	return ok;
}

bool point(POINT pos, int x, int y) {
	return pos.x == x && pos.y == y;
}

}  // namespace

int main() {
	g_DispWidth = 640;
	g_DispHeight = 480;
	rs2_input_backend_reset();
	g_Cursor.Center();
	rs2_input_stub_set_cursor(22, 45);
	g_Cursor.ScanInput();
	bool ok = expect(point(g_Cursor.GetPos(), 22, 45) && point(GetCursorPosClient(), 22, 45),
	                 "menu tracking must not warp the desktop pointer");
	rs2_input_stub_set_cursor(29, 43);
	g_Cursor.ScanInput();
	ok &= expect(point(g_Cursor.GetPos(), 29, 43) && point(g_Cursor.GetDelta(), 7, -2),
	             "successive client samples are absolute, not offsets from center");
	g_Cursor.Lock();
	rs2_input_stub_set_cursor(328, 230);
	g_Cursor.ScanInput();
	ok &= expect(point(g_Cursor.GetPos(), 29, 43) && point(g_Cursor.GetDelta(), 8, -10),
	             "camera drag keeps its anchor and reports relative motion");
	g_Cursor.ScanInput();
	ok &= expect(point(g_Cursor.GetDelta(), 0, 0), "stationary drag must not drift");
	g_Cursor.Release();
	g_Cursor.ScanInput();
	ok &= expect(point(g_Cursor.GetPos(), 29, 43), "unlock returns to the menu anchor");
	g_Cursor.ScanInput(true);
	ok &= expect(point(g_Cursor.GetDelta(), 0, 0), "enter arrow mode without an initial jump");
	rs2_input_stub_set_cursor(310, 245);
	g_Cursor.ScanInput(true);
	ok &= expect(point(g_Cursor.GetDelta(), -10, 5), "forced relative motion");
	g_Cursor.ScanInput();
	ok &= expect(point(g_Cursor.GetPos(), 29, 43), "leave arrow mode at the anchor");
	rs2_input_stub_set_cursor(-8, 500);
	g_Cursor.ScanInput();
	ok &= expect(point(g_Cursor.GetPos(), 0, 479), "client boundaries on LP64");
	return ok ? 0 : 1;
}
