#include <d3dx8.h>

#include <cstdio>
#include <cstring>

#define CHECK(expr) do { if (!(expr)) { \
  std::fprintf(stderr, "texture test line %d: %s\n", __LINE__, #expr); return 1; \
} } while (0)

int main(int argc, char **argv) {
	CHECK(argc == 2);
	IDirect3DDevice8 dev;
	IDirect3DTexture8 *tex = nullptr;
	CHECK(FAILED(dev.CreateTexture(0, 1, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &tex)));
	CHECK(!tex);
	CHECK(dev.CreateTexture(4, 2, 1, 0, D3DFMT_A4R4G4B4, D3DPOOL_MANAGED, &tex) == S_OK);
	CHECK(tex->GetLevelCount() == 1);
	D3DSURFACE_DESC desc{};
	CHECK(tex->GetLevelDesc(0, &desc) == S_OK && desc.Width == 4 && desc.Height == 2);
	CHECK(FAILED(tex->GetLevelDesc(1, &desc)));
	D3DLOCKED_RECT lock{};
	const RECT invalid = {0, 0, 5, 1}, area = {2, 1, 3, 2};
	CHECK(FAILED(tex->LockRect(0, &lock, &invalid, 0)));
	const unsigned version = tex->rs2_version();
	CHECK(tex->LockRect(0, &lock, &area, 0) == S_OK && lock.Pitch == 8);
	CHECK(!tex->rs2_rgba());
	CHECK(FAILED(tex->LockRect(0, &lock, nullptr, 0)));
	const WORD pixel = 0x8f32;
	std::memcpy(lock.pBits, &pixel, sizeof pixel);
	CHECK(tex->UnlockRect(0) == S_OK && tex->rs2_version() != version);
	CHECK(FAILED(tex->UnlockRect(0)));
	const BYTE expected[] = {255, 51, 34, 136};
	CHECK(!std::memcmp(tex->rs2_rgba() + 24, expected, sizeof expected));
	CHECK(tex->rs2_rgba()[0] == 0);
	const unsigned uploaded = tex->rs2_version();
	CHECK(tex->LockRect(0, &lock, nullptr, D3DLOCK_READONLY) == S_OK);
	CHECK(tex->UnlockRect(0) == S_OK && tex->rs2_version() == uploaded);

	CHECK(FAILED(dev.SetTexture(2, tex)));
	CHECK(dev.SetTexture(1, tex) == S_OK && tex->Release() == 1);
	IDirect3DBaseTexture8 *bound = nullptr;
	CHECK(dev.GetTexture(1, &bound) == S_OK && bound == tex);
	CHECK(dev.SetTexture(1, nullptr) == S_OK && bound->Release() == 0);

	CHECK(dev.CreateTexture(4, 2, 0, 0, D3DFMT_X8R8G8B8, D3DPOOL_MANAGED, &tex) == S_OK);
	CHECK(tex->GetLevelCount() == 3);
	CHECK(tex->GetLevelDesc(1, &desc) == S_OK && desc.Width == 2 && desc.Height == 1);
	CHECK(tex->GetLevelDesc(2, &desc) == S_OK && desc.Width == 1 && desc.Height == 1);
	CHECK(FAILED(tex->GetLevelDesc(3, &desc)));
	CHECK(tex->rs2_rgba()[3] == 255);
	tex->Release();

	auto load = [&](D3DCOLOR key) {
		return D3DXCreateTextureFromFileExA(&dev, argv[1], 0, 0, 1, 0, D3DFMT_A8R8G8B8,
		    D3DPOOL_MANAGED, 0, 0, key, nullptr, nullptr, &tex);
	};
#if RS2_HAVE_PNG
	CHECK(load(0) == S_OK && tex->rs2_width() == 256 && tex->rs2_height() == 256);
	const BYTE *rgb = tex->rs2_rgba();
	const D3DCOLOR key = 0xff000000u | rgb[0] << 16 | rgb[1] << 8 | rgb[2];
	CHECK(rgb[3] == 255);
	tex->Release();
	CHECK(load(key) == S_OK && tex->rs2_rgba()[3] == 0);
	tex->Release();
#else
	CHECK(FAILED(load(0)) && !tex);
#endif
	const auto hr = D3DXCreateTextureFromResourceExA(&dev, nullptr, "OPENING", 0, 0, 1, 0,
	    D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, 0, 0, 0, nullptr, nullptr, &tex);
#if RS2_HAVE_SDL2
	CHECK(hr == S_OK && tex->rs2_width() == 128 && tex->rs2_height() == 128);
	tex->Release();
#else
	CHECK(FAILED(hr) && !tex);
#endif
	return 0;
}
