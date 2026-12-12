#include "ffp_gl.h"

#include <algorithm>
#include <cstdint>
#include <new>
#include <vector>

namespace {

struct Texture final : IDirect3DTexture8 {
	ULONG refs = 1;
	D3DSURFACE_DESC desc;
	UINT levels;
	UINT bpp;
	bool locked = false;
	bool read_only = false;
	unsigned revision = 1;
	std::vector<BYTE> pixels;
	std::vector<BYTE> rgba;

	Texture(UINT w, UINT h, UINT count, D3DFORMAT format)
	    : desc{format, D3DRTYPE_TEXTURE, 0, 0, w, h}, levels(count),
	      bpp(format == D3DFMT_A4R4G4B4 ? 2u : 4u), pixels(w * h * bpp) {}

	ULONG AddRef() override { return ++refs; }
	ULONG Release() override {
		if (--refs) return refs;
#if RS2_HAVE_OPENGL
		rs2_ffp_gl_forget_texture(this);
#endif
		delete this;
		return 0;
	}

	UINT rs2_width() const override { return desc.Width; }
	UINT rs2_height() const override { return desc.Height; }
	unsigned rs2_version() const override { return revision; }
	UINT GetLevelCount() override { return levels; }

	HRESULT GetLevelDesc(UINT level, D3DSURFACE_DESC *out) override {
		if (!out || level >= levels) return D3DERR_INVALIDCALL;
		*out = desc;
		out->Width = std::max(1u, desc.Width >> level);
		out->Height = std::max(1u, desc.Height >> level);
		return S_OK;
	}

	// The game writes only level zero. GL derives the rest after each update.
	HRESULT LockRect(UINT level, D3DLOCKED_RECT *out, const RECT *area, DWORD flags) override {
		if (level || !out || locked) return D3DERR_INVALIDCALL;
		const auto w = desc.Width, h = desc.Height;
		if (area && (area->left < 0 || area->top < 0 || area->right <= area->left ||
		             area->bottom <= area->top || area->right > static_cast<LONG>(w) ||
		             area->bottom > static_cast<LONG>(h))) return D3DERR_INVALIDCALL;
		locked = true;
		read_only = (flags & D3DLOCK_READONLY) != 0;
		out->Pitch = static_cast<INT>(w * bpp);
		out->pBits = pixels.data() + (area ? (area->top * w + area->left) * bpp : 0);
		return S_OK;
	}

	HRESULT UnlockRect(UINT level) override {
		if (level || !locked) return D3DERR_INVALIDCALL;
		if (!read_only) {
			++revision;
			rgba.clear();
		}
		locked = false;
		return S_OK;
	}

	const unsigned char *rs2_rgba() override {
		if (locked) return nullptr;
		if (!rgba.empty()) return rgba.data();
		rgba.resize(desc.Width * desc.Height * 4);
		for (size_t i = 0, j = 0; i < pixels.size(); i += bpp, j += 4) {
			if (bpp == 2) {
				rgba[j] = (pixels[i+1] & 15) * 17;
				rgba[j+1] = (pixels[i] >> 4) * 17;
				rgba[j+2] = (pixels[i] & 15) * 17;
				rgba[j+3] = (pixels[i+1] >> 4) * 17;
			} else {
				rgba[j] = pixels[i+2];
				rgba[j+1] = pixels[i+1];
				rgba[j+2] = pixels[i];
				rgba[j+3] = desc.Format == D3DFMT_X8R8G8B8 ? 255 : pixels[i+3];
			}
		}
		return rgba.data();
	}
};

}  // namespace

HRESULT IDirect3DDevice8::CreateTexture(UINT width, UINT height, UINT levels, DWORD usage,
                                       D3DFORMAT format, DWORD, IDirect3DTexture8 **out) {
	if (!out) return D3DERR_INVALIDCALL;
	*out = nullptr;
	if (!width || !height || width > 8192 || height > 8192) return D3DERR_INVALIDCALL;
	if (usage || (format != D3DFMT_A8R8G8B8 && format != D3DFMT_X8R8G8B8 &&
	              format != D3DFMT_A4R4G4B4)) return E_NOTIMPL;
	UINT full = 1;
	for (UINT side = std::max(width, height); side > 1; side >>= 1) ++full;
	if (levels > full) return D3DERR_INVALIDCALL;
	try {
		*out = new Texture(width, height, levels ? levels : full, format);
	} catch (const std::bad_alloc &) {
		return E_FAIL;
	}
	return S_OK;
}

HRESULT IDirect3DDevice8::SetTexture(DWORD stage, IDirect3DTexture8 *texture) {
	if (stage >= 2) return D3DERR_INVALIDCALL;
	auto &old = rs2_stages[stage].texture;
	if (old != texture) {
		if (texture) texture->AddRef();
		if (old) old->Release();
		old = texture;
	}
#if RS2_HAVE_OPENGL
	rs2_ffp_gl_select_texture(static_cast<unsigned>(stage), texture);
#endif
	return S_OK;
}

HRESULT IDirect3DDevice8::GetTexture(DWORD stage, IDirect3DBaseTexture8 **out) {
	if (!out || stage >= 2) return D3DERR_INVALIDCALL;
	*out = rs2_stages[stage].texture;
	if (*out) (*out)->AddRef();
	return S_OK;
}
