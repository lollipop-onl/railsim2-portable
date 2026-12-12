// Native texture and text atlas, no window or GL context.
#include "headers.h"
#include "graphic.h"
#include "draw.h"
#include "texture.h"
#include "rs2_font.h"

#include <cstdio>
#include <cstring>

namespace {

bool expect(bool ok, const char *label) {
	if (!ok) std::fprintf(stderr, "font: %s\n", label);
	return ok;
}

bool mask_test() {
	CTexture atlas;
	if (!atlas.Create(4, 4)) return false;
	auto *tex = atlas.GetObject();
	const BYTE mask[] = {255, 0, 0, 128};
	auto stamp = [&](int x, int y) {
		return rs2_font_blit(tex, x, y, mask, 2, 2, 0xff123456, 0x80abcdef);
	};
	if (!expect(stamp(1, 1), "upload mask and shadow")) return false;
	D3DLOCKED_RECT lock;
	if (FAILED(tex->LockRect(0, &lock, nullptr, D3DLOCK_READONLY))) return false;
	const WORD expected[4][4] = {
	    {0, 0, 0, 0}, {0, 0xf135, 0, 0}, {0, 0x8ace, 0x8135, 0}, {0, 0, 0x4ace, 0x4ace}};
	bool ok = !stamp(0, 0);
	for (int j = 0; j < 4; ++j)
		ok &= !std::memcmp(static_cast<BYTE *>(lock.pBits) + j * lock.Pitch,
		                   expected[j], sizeof(expected[j]));
	tex->UnlockRect(0);
	if (!expect(ok, "pitch, alpha, shadow, locked texture")) return false;
	if (!expect(stamp(-1, -1) && stamp(3, 3), "clip at both corners")) return false;
	const auto *rgba = tex->rs2_rgba();
	if (!expect(rgba && rgba[3] == 136 && rgba[63] == 255 && rgba[7] == 0,
	            "partial coverage, opaque edge and transparent padding")) return false;
	const BYTE blank[4] = {};
	if (!rs2_font_blit(tex, 1, 1, blank, 2, 2, 0xffffffff, 0xff000000)) return false;
	rgba = tex->rs2_rgba();
	return expect(rgba[3] == 136 && rgba[63] == 0 && rgba[23] == 0,
	              "reused atlas cell clears previous text and shadow only");
}

bool text_test() {
	const char jp[] = "\x93\xfa\x96\x7b\x8c\xea";
	int w, h;
	CalcTextRect(&w, &h, "", nullptr);
	if (!expect(w == 0 && h == 0, "empty")) return false;
	CalcTextRect(&w, &h, "RailSim2\r\nA\tB", nullptr);
	if (!expect(w > 48 && h == 24, "line breaks and tab stops")) return false;
	CalcTextRect(&w, &h, jp, nullptr);
	if (!expect(w > 0 && h == 12, "CP932 label fits atlas row")) return false;
	CTexture atlas;
	if (!atlas.Create(128, 16)) return false;
#if RS2_HAVE_FREETYPE
	if (!expect(atlas.DrawInText(0, 0, jp, nullptr, 0xffffffff, 0xff000000, w, h) &&
	            atlas.DrawInText(64, 0, "RailSim2", nullptr), "rasterize both labels")) return false;
	const auto *rgba = atlas.GetObject()->rs2_rgba();
	if (!rgba) return false;
	int jp_pixels = 0, en_pixels = 0;
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 128; ++x) {
			const BYTE *pixel = rgba + (y * 128 + x) * 4;
			if (!pixel[3]) continue;
			if (x < 64) {
				if (x > w || y > h) return false;
				++jp_pixels;
			} else {
				if (y >= h) return false;
				++en_pixels;
			}
		}
	}
	std::printf("font: CP932 %d x %d (%d pixels), Latin %d pixels\n", w, h, jp_pixels, en_pixels);
	return expect(jp_pixels > 30 && en_pixels > 30, "non-empty text");
#else
	return expect(w == 36 && !atlas.DrawInText(0, 0, jp, nullptr), "no FreeType in check");
#endif
}

}  // namespace

int main() {
	IDirect3DDevice8 device;
	sv3.pDev = &device;
	CTexList list;
	bool ok = expect(!list.Get(TRUE, "MISSING"), "missing texture");
	ok &= mask_test();
	ok &= text_test();
	sv3.pDev = nullptr;
	return ok ? 0 : 1;
}
