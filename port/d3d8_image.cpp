// D3DX file and resource entry points used by CTexList.
#define RS2_PATH_NO_FOPEN_WRAP 1
#include <d3d8.h>

#if RS2_HAVE_PNG
#include <png.h>
#endif
#if RS2_HAVE_SDL2
#include <SDL.h>
#endif

namespace {

#if RS2_HAVE_SDL2 || RS2_HAVE_PNG
HRESULT upload(IDirect3DDevice8 *dev, UINT w, UINT h, UINT levels, const BYTE *bgra, UINT pitch,
               D3DCOLOR key, IDirect3DTexture8 **out) {
	IDirect3DTexture8 *tex = nullptr;
	HRESULT hr = dev->CreateTexture(w, h, levels, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &tex);
	if (FAILED(hr)) return hr;
	D3DLOCKED_RECT rect;
	hr = tex->LockRect(0, &rect, nullptr, 0);
	if (FAILED(hr)) {
		tex->Release();
		return hr;
	}
	for (UINT y = 0; y < h; ++y) {
		auto *row = reinterpret_cast<D3DCOLOR *>(static_cast<BYTE *>(rect.pBits) + rect.Pitch * y);
		std::memcpy(row, bgra + pitch * y, w * 4);
		if (key) {
			for (UINT x = 0; x < w; ++x)
				if (row[x] == key) row[x] = 0;
		}
	}
	tex->UnlockRect(0);
	*out = tex;
	return S_OK;
}
#endif

}  // namespace

HRESULT rs2_load_texture(IDirect3DDevice8 *dev, LPCSTR name, D3DCOLOR key,
                         bool resource, IDirect3DTexture8 **out, UINT levels) {
	if (!out) return D3DERR_INVALIDCALL;
	*out = nullptr;
	if (!dev || !name) return D3DERR_INVALIDCALL;
	(void)key;
	(void)levels;
	if (resource && std::strcmp(name, "OPENING") != 0) return E_NOTIMPL;
#if RS2_HAVE_PNG
	if (!resource) {
		png_image image{};
		image.version = PNG_IMAGE_VERSION;
		if (png_image_begin_read_from_file(&image, name)) {
			image.format = PNG_FORMAT_BGRA;
			if (image.width > 8192 || image.height > 8192) {
				png_image_free(&image);
				return E_FAIL;
			}
			std::vector<BYTE> pixels(PNG_IMAGE_SIZE(image));
			const bool ok = png_image_finish_read(&image, nullptr, pixels.data(), 0, nullptr);
			png_image_free(&image);
			if (!ok) return E_FAIL;
			return upload(dev, image.width, image.height, levels, pixels.data(), 4 * image.width, key, out);
		}
		png_image_free(&image);
	}
#endif
#if RS2_HAVE_SDL2
	static const BYTE opening[] = {
#include "opening.inc"
	};
	SDL_Surface *bmp = resource ? SDL_LoadBMP_RW(SDL_RWFromConstMem(opening, sizeof opening), 1)
	                            : SDL_LoadBMP(name);
	if (!bmp) return E_FAIL;
	SDL_Surface *converted = SDL_ConvertSurfaceFormat(bmp, SDL_PIXELFORMAT_BGRA32, 0);
	SDL_FreeSurface(bmp);
	if (!converted) return E_FAIL;
	HRESULT hr = upload(dev, converted->w, converted->h, levels, static_cast<BYTE *>(converted->pixels),
	                    converted->pitch, key, out);
	SDL_FreeSurface(converted);
	return hr;
#else
	return E_NOTIMPL;
#endif
}
