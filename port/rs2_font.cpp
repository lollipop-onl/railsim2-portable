#include "rs2_font.h"
#include "rs2_text.h"

#include <algorithm>
#include <cstdlib>
#include <vector>

#if RS2_HAVE_FREETYPE
#include <ft2build.h>
#include FT_FREETYPE_H
#endif

namespace {

// Both CreateFont sites request the 12px FONT_HEIGHT in Const.h. The atlas
// reserves exactly one more pixel for the shadow, regardless of face metrics.
constexpr int line_height = 12;
constexpr int half_width = line_height / 2;

#if RS2_HAVE_FREETYPE
struct Fonts {
	FT_Library library = nullptr;
	std::vector<FT_Face> faces;

	Fonts() {
		if (FT_Init_FreeType(&library)) return;
		const char *paths[] = {
		    std::getenv("RS2_FONT_PATH"),
		    u8"/System/Library/Fonts/\u30d2\u30e9\u30ae\u30ce\u89d2\u30b4\u30b7\u30c3\u30af W3.ttc",
		    "/System/Library/Fonts/Hiragino Sans GB.ttc",
		    "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
		    "/usr/share/fonts/google-noto-cjk/NotoSansCJK-Regular.ttc",
		    "/usr/share/fonts/opentype/ipafont-gothic/ipag.ttf",
		    "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
		    "/usr/share/fonts/dejavu/DejaVuSans.ttf",
		    "/System/Library/Fonts/Helvetica.ttc",
		};
		for (const char *path : paths) {
			FT_Face face;
			if (!path || !*path || FT_New_Face(library, path, 0, &face)) continue;
			if (FT_Set_Pixel_Sizes(face, 0, line_height)) FT_Done_Face(face);
			else faces.push_back(face);
		}
	}

	~Fonts() {
		for (auto face : faces) FT_Done_Face(face);
		if (library) FT_Done_FreeType(library);
	}

	FT_GlyphSlot load(unsigned code, bool draw) {
		for (auto face : faces) {
			const auto index = FT_Get_Char_Index(face, code);
			if (!index) continue;
			if (!FT_Load_Glyph(face, index, FT_LOAD_NO_BITMAP | (draw ? FT_LOAD_RENDER : 0)))
				return face->glyph;
		}
		return nullptr;
	}
};

Fonts &fonts() {
	static Fonts instance;
	return instance;
}
#endif

struct Mask {
	int left, top, width, height;
	std::vector<BYTE> pixels;
};

void layout(const char *text, int &width, int &height, Mask *mask) {
	width = height = 0;
	if (!text || !*text) return;
	int x = 0;
	height = line_height;
	const auto utf8 = rs2_cp932_to_utf8(text);
	for (std::size_t i = 0; i < utf8.size();) {
		unsigned code = static_cast<unsigned char>(utf8[i++]);
		// CP932 maps to Unicode's BMP, at most three UTF-8 bytes.
		if (code >= 0x80) {
			const int extra = code >= 0xe0 ? 2 : 1;
			code &= extra == 2 ? 15 : 31;
			for (int n = 0; n < extra && i < utf8.size(); ++n)
				code = (code << 6) | (utf8[i++] & 63);
		}
		if (code == '\r') continue;
		if (code == '\n') {
			x = 0;
			height += line_height;
			continue;
		}
		if (code == '\t') {
			x += 8 * half_width - x % (8 * half_width);
			width = std::max(width, x);
			continue;
		}
		int advance = (code < 128 || (code >= 0xff61 && code <= 0xff9f)) ? half_width : line_height;
#if RS2_HAVE_FREETYPE
		auto glyph = fonts().load(code, mask != nullptr);
		if (!glyph) glyph = fonts().load('?', mask != nullptr);
		if (glyph) {
			advance = static_cast<int>(glyph->advance.x >> 6);
			if (mask) {
				const auto &bm = glyph->bitmap;
				const int left = x + glyph->bitmap_left - mask->left;
				const int top = height - 2 - glyph->bitmap_top - mask->top;
				for (unsigned row = 0; row < bm.rows; ++row) {
					const int y = top + static_cast<int>(row);
					if (y < 0 || y >= mask->height) continue;
					for (unsigned col = 0; col < bm.width; ++col) {
						const int dx = left + static_cast<int>(col);
						if (dx < 0 || dx >= mask->width) continue;
						auto &dst = mask->pixels[y * mask->width + dx];
						dst = std::max(dst, bm.buffer[static_cast<int>(row) * bm.pitch + col]);
					}
				}
			}
		}
#else
		(void)mask;
#endif
		x += advance;
		width = std::max(width, x);
	}
}

WORD packed(D3DCOLOR c, unsigned coverage) {
	const unsigned a = ((c >> 24) * coverage + 127) / 255;
	if (a < 16) return 0;
	return static_cast<WORD>(((a & 0xf0) << 8) | ((c >> 12) & 0xf00) |
	                         ((c >> 8) & 0xf0) | ((c >> 4) & 15));
}

}  // namespace

void rs2_font_measure(const char *text, int &width, int &height) {
	layout(text, width, height, nullptr);
}

bool rs2_font_blit(IDirect3DTexture8 *texture, int x, int y, const BYTE *mask,
                   int width, int height, D3DCOLOR color, D3DCOLOR shadow) {
	D3DSURFACE_DESC desc;
	if (!texture || !mask || width <= 0 || height <= 0 ||
	    FAILED(texture->GetLevelDesc(0, &desc)) || desc.Format != D3DFMT_A4R4G4B4) return false;
	const int pad = shadow ? 1 : 0;
	const int right = std::min<long long>(desc.Width, static_cast<long long>(x) + width + pad);
	const int bottom = std::min<long long>(desc.Height, static_cast<long long>(y) + height + pad);
	if (right <= std::max(0, x) || bottom <= std::max(0, y)) return true;

	D3DLOCKED_RECT lock;
	if (FAILED(texture->LockRect(0, &lock, nullptr, 0))) return false;
	auto coverage = [&](int u, int v) -> BYTE {
		if (u < 0 || u >= width || v < 0 || v >= height) return 0;
		return mask[v * width + u];
	};
	for (int j = std::max(0, y); j < bottom; ++j) {
		auto *row = reinterpret_cast<WORD *>(static_cast<BYTE *>(lock.pBits) + j * lock.Pitch);
		for (int i = std::max(0, x); i < right; ++i) {
			const int u = i - x, v = j - y;
			WORD pixel = packed(color, coverage(u, v));
			if (!pixel && shadow)
				pixel = packed(shadow, std::max(coverage(u, v-1), coverage(u-1, v-1)));
			row[i] = pixel;
		}
	}
	return SUCCEEDED(texture->UnlockRect(0));
}

bool rs2_font_draw(IDirect3DTexture8 *texture, int x, int y, const char *text,
                   D3DCOLOR color, D3DCOLOR shadow, int width, int height) {
#if RS2_HAVE_FREETYPE
	if (fonts().faces.empty()) return false;
#else
	return false;
#endif
	if (!texture || !text) return false;
	if (width < 0 || height < 0) rs2_font_measure(text, width, height);
	const int tw = texture->rs2_width(), th = texture->rs2_height();
	if (x >= tw || y >= th || x < -width || y < -height) return true;
	// Keep one extra source pixel above/left for shadows crossing a clipped edge.
	const int left = std::max(0, -x - 1), top = std::max(0, -y - 1);
	Mask mask{left, top, std::min(width - left, tw - (x + left)),
	          std::min(height - top, th - (y + top)), {}};
	if (mask.width <= 0 || mask.height <= 0) return true;
	mask.pixels.resize(mask.width * mask.height);
	layout(text, width, height, &mask);
	return rs2_font_blit(texture, x + left, y + top, mask.pixels.data(),
	                     mask.width, mask.height, color, shadow);
}
