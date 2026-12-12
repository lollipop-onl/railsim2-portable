// Read the back buffer before Present: device HRESULTs only cover CPU recording.

#include "ffp_gl.h"
#include "ffp_state.h"
#include "ffp_window.h"

#include <d3dx8.h>

#if defined(__APPLE__)
#define GL_SILENCE_DEPRECATION 1
#include <OpenGL/gl3.h>
#else
#define GL_GLEXT_PROTOTYPES 1
#include <GL/glcorearb.h>
#endif

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {

using Color = std::uint32_t;

struct VtxTL {
	float x, y, z, rhw;
	Color d;
};

constexpr int kWidth = 640;
constexpr int kHeight = 480;

bool pixel(const char *label, int x, int y, Color expected) {
	unsigned char rgba[4]{};
	glReadPixels(x, kHeight - 1 - y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
	const GLenum error = glGetError();
	const Color rgb = (rgba[0] << 16) | (rgba[1] << 8) | rgba[2];
	if (error == GL_NO_ERROR && rgb == (expected & 0xffffffu)) return true;
	std::fprintf(stderr, "rs2_ffp_smoke: %s (%d,%d) expected #%06x, got #%06x, GL error 0x%x\n",
	             label, x, y, expected & 0xffffffu, rgb, error);
	return false;
}

bool link_programs() {
	const DWORD formats[] = {RS2_FVF_TL, RS2_FVF_TLX, RS2_FVF_L, RS2_FVF_LX,
	                         RS2_FVF_LX2, RS2_FVF_N, RS2_FVF_NX, RS2_FVF_NX2, RS2_FVF_S};
	for (DWORD fvf : formats) {
		Rs2FfpProgramHandle handle = nullptr;
		unsigned name = 0;
		if (!rs2_ffp_program_for_key(rs2_ffp_shader_key(fvf), &handle) ||
		    !rs2_ffp_gl_link(handle, &name) || !name) {
			std::fprintf(stderr, "rs2_ffp_smoke: link failed for FVF 0x%lx\n",
			             static_cast<unsigned long>(fvf));
			return false;
		}
	}
	return true;
}

bool draw_triangle(IDirect3DDevice8 &dev, float z, Color color) {
	const VtxTL tri[] = {
	    {320.0f, 80.0f, z, 1.0f, color},
	    {520.0f, 400.0f, z, 1.0f, color},
	    {120.0f, 400.0f, z, 1.0f, color},
	};
	return dev.DrawPrimitiveUP(D3DPT_TRIANGLELIST, 1, tri, sizeof(VtxTL)) == S_OK;
}

bool depth_and_color(IDirect3DDevice8 &dev) {
	constexpr Color background = 0xff202020, near_color = 0xff33cc66, far_color = 0xff9933ee;
	if (dev.SetRenderState(D3DRS_LIGHTING, FALSE) != S_OK ||
	    dev.SetVertexShader(RS2_FVF_TL) != S_OK ||
	    dev.Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, background, 1.0f, 0) != S_OK)
		return false;
	if (!draw_triangle(dev, 0.25f, near_color) || !pixel("triangle", 320, 240, near_color) ||
	    !pixel("background", 16, 16, background)) return false;
	float depth = 0;
	glReadPixels(320, 240, 1, 1, GL_DEPTH_COMPONENT, GL_FLOAT, &depth);
	if (!(depth > 0.24999f && depth < 0.25001f)) {
		std::fprintf(stderr, "rs2_ffp_smoke: expected D3D depth 0.25, got %f\n", depth);
		return false;
	}
	return dev.SetRenderState(D3DRS_ZWRITEENABLE, FALSE) == S_OK &&
	       draw_triangle(dev, 0.75f, far_color) && pixel("occluded", 320, 240, near_color) &&
	       dev.Clear(0, nullptr, D3DCLEAR_ZBUFFER, 0, 1.0f, 0) == S_OK &&
	       draw_triangle(dev, 0.75f, far_color) && pixel("depth clear", 320, 240, far_color);
}

bool draw_quad(IDirect3DDevice8 &dev, float repeat = 1) {
	struct VtxTLX {
		float x, y, z, rhw;
		Color d;
		float u, v;
	};
	// Same half-pixel offset and winding as lib/draw.cpp TexMap2DRect.
	const VtxTLX quad[] = {
	    {15.5f, 15.5f, 0, 1, 0xffffffff, 0, 0},
	    {17.5f, 15.5f, 0, 1, 0xffffffff, repeat, 0},
	    {17.5f, 17.5f, 0, 1, 0xffffffff, repeat, repeat},
	    {15.5f, 17.5f, 0, 1, 0xffffffff, 0, repeat},
	};
	return dev.DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 2, quad, sizeof(VtxTLX)) == S_OK;
}

bool write_texture(IDirect3DTexture8 *texture, Color first, Color mask = 0xffffffff) {
	D3DLOCKED_RECT rect{};
	if (texture->LockRect(0, &rect, nullptr, 0) != S_OK) return false;
	const Color top[] = {first & mask, 0xff00ff00 & mask}, bottom[] = {0xff0000ff & mask, mask};
	std::memcpy(rect.pBits, top, sizeof(top));
	std::memcpy(static_cast<BYTE *>(rect.pBits) + rect.Pitch, bottom, sizeof(bottom));
	return texture->UnlockRect(0) == S_OK;
}

bool minified_pixels(IDirect3DDevice8 &dev) {
	IDirect3DTexture8 *tex = nullptr;
	if (dev.CreateTexture(2, 2, 0, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &tex) != S_OK ||
	    !tex) return false;
	const bool selected = dev.SetTexture(0, tex) == S_OK;
	tex->Release();
	// Three repetitions in two pixels select the 1x1 average. Without
	// mipmaps, the first pixel samples the lower-right texel at UV 0.75.
	return selected && tex->GetLevelCount() == 2 &&
	       write_texture(tex, 0xffff0000, 0xff808080) && draw_quad(dev, 3) &&
	       pixel("point mip", 16, 16, 0x404040) &&
	       dev.SetTextureStageState(0, D3DTSS_MIPFILTER, D3DTEXF_NONE) == S_OK &&
	       draw_quad(dev, 3) && pixel("mip off", 16, 16, 0x808080) &&
	       dev.SetTextureStageState(0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR) == S_OK &&
	       dev.SetTextureStageState(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR) == S_OK &&
	       write_texture(tex, 0xffff0000, 0xff404040) && draw_quad(dev, 3) &&
	       pixel("updated linear mip", 16, 16, 0x202020) && dev.SetTexture(0, nullptr) == S_OK;
}

bool textured_pixels(IDirect3DDevice8 &dev) {
	IDirect3DTexture8 *tex = nullptr;
	if (dev.SetVertexShader(RS2_FVF_TLX) != S_OK ||
	    dev.CreateTexture(2, 2, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &tex) != S_OK ||
	    !tex) return false;
	const bool selected = dev.SetTexture(0, tex) == S_OK;
	tex->Release();
	if (!selected || !write_texture(tex, 0xffff0000) || !draw_quad(dev) ||
	    !pixel("top left", 16, 16, 0xff0000) || !pixel("top right", 17, 16, 0x00ff00) ||
	    !pixel("bottom left", 16, 17, 0x0000ff) || !pixel("bottom right", 17, 17, 0xffffff))
		return false;

	if (!write_texture(tex, 0xff3355ff) || !draw_quad(dev) ||
	    !pixel("updated without rebinding", 16, 16, 0x3355ff)) return false;

	const float translate[] = {1, 0, 0, 0, 0, 1, 0, 0, 0.5f, 0, 1, 0, 0, 0, 0, 1};
	if (dev.SetTransform(D3DTS_TEXTURE0, translate) != S_OK ||
	    dev.SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2) != S_OK ||
	    !draw_quad(dev) || !pixel("translated UV", 16, 16, 0x00ff00)) return false;

	return dev.SetTexture(1, tex) == S_OK && dev.SetTexture(0, nullptr) == S_OK &&
	       dev.SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_MODULATE) == S_OK &&
	       draw_quad(dev) && pixel("stage one", 16, 16, 0x3355ff) &&
	       dev.SetTexture(1, nullptr) == S_OK && draw_quad(dev) &&
	       pixel("unbound", 16, 16, 0xffffff) &&
	       dev.SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE) == S_OK &&
	       dev.SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE) == S_OK &&
	       minified_pixels(dev);
}

bool lighting_and_fog(IDirect3DDevice8 &dev) {
	rs2_ffp_state_reset();
	struct VtxN {
		float x, y, z, nx, ny, nz;
		Color d;
	};
	const VtxN tri[] = {
	    {0, 0.75f, 0.5f, 0, 0, -1, 0xffffffff},
	    {0.75f, -0.75f, 0.5f, 0, 0, -1, 0xffffffff},
	    {-0.75f, -0.75f, 0.5f, 0, 0, -1, 0xffffffff},
	};
	auto draw = [&](const char *label, Color color) {
		return dev.DrawPrimitiveUP(D3DPT_TRIANGLELIST, 1, tri, sizeof(VtxN)) == S_OK &&
		       pixel(label, 320, 240, color);
	};
	D3DLIGHT8 sun{};
	sun.Type = D3DLIGHT_DIRECTIONAL;
	sun.Direction = D3DVECTOR(0, 0, 2);
	sun.Diffuse = {1, 0, 0, 1};
	D3DMATERIAL8 mat{};
	mat.Diffuse = {0.8f, 0, 0, 1};
	mat.Ambient = {0, 0.4f, 0, 1};
	mat.Emissive = {0, 0, 0.4f, 1};
	if (dev.Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, 0, 1, 0) != S_OK ||
	    dev.SetVertexShader(RS2_FVF_N) != S_OK ||
	    dev.SetRenderState(D3DRS_DIFFUSEMATERIALSOURCE, D3DMCS_MATERIAL) != S_OK ||
	    dev.SetRenderState(D3DRS_AMBIENT, 0xff00ff00) != S_OK ||
	    dev.SetMaterial(&mat) != S_OK || dev.SetLight(0, &sun) != S_OK ||
	    dev.LightEnable(0, TRUE) != S_OK || !draw("sun and ambient", 0xcc6666) ||
	    dev.LightEnable(0, FALSE) != S_OK || !draw("ambient and emissive", 0x006666))
		return false;

	// With eye.z = 0.5, a [0,1] range gives half fog even at color alpha 0.
	return dev.SetRenderState(D3DRS_FOGENABLE, TRUE) == S_OK &&
	       dev.SetRenderState(D3DRS_FOGCOLOR, 0x00000000) == S_OK &&
	       dev.SetRenderState(D3DRS_FOGVERTEXMODE, D3DFOG_LINEAR) == S_OK &&
	       dev.SetRenderState(D3DRS_FOGEND, 0x3f800000) == S_OK &&
	       draw("half vertex fog", 0x003333) &&
	       dev.SetRenderState(D3DRS_FOGTABLEMODE, D3DFOG_LINEAR) == S_OK &&
	       dev.SetRenderState(D3DRS_FOGCOLOR, 0x00224466) == S_OK &&
	       dev.SetRenderState(D3DRS_FOGEND, 0x3e800000) == S_OK &&
	       draw("saturated table fog", 0x224466);
}

bool stencil_pixel(int x, unsigned expected) {
	unsigned char value = 0;
	glReadPixels(x, 240, 1, 1, GL_STENCIL_INDEX, GL_UNSIGNED_BYTE, &value);
	const GLenum error = glGetError();
	if (error == GL_NO_ERROR && value == expected) return true;
	std::fprintf(stderr, "rs2_ffp_smoke: stencil x=%d expected %u, got %u, GL error 0x%x\n",
	             x, expected, static_cast<unsigned>(value), error);
	return false;
}

bool shadow_volume(IDirect3DDevice8 &dev) {
	rs2_ffp_state_reset();
	// The front face is visible across the receiver at z=0.5. The back
	// face passes depth only on the left, cancelling the front face there.
	const float faces[][3] = {
	    {0, 1, 0.25f}, {1, -1, 0.25f}, {-1, -1, 0.25f},
	    {0, 1, 0.50f}, {-1, -1, 0.25f}, {1, -1, 0.75f},
	};
	auto volume = [&]() {
		return dev.DrawPrimitiveUP(D3DPT_TRIANGLELIST, 2, faces, sizeof(faces[0])) == S_OK;
	};
	if (dev.Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL,
	              0xffff00ff, 0.5f, 0) != S_OK || dev.SetVertexShader(RS2_FVF_S) != S_OK)
		return false;
	dev.SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
	dev.SetRenderState(D3DRS_STENCILENABLE, TRUE);
	dev.SetRenderState(D3DRS_STENCILFUNC, D3DCMP_ALWAYS);
	dev.SetRenderState(D3DRS_STENCILREF, 1);
	dev.SetRenderState(D3DRS_STENCILMASK, 0xffffffff);
	dev.SetRenderState(D3DRS_STENCILWRITEMASK, 0xffffffff);
	dev.SetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_INCR);
	dev.SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ZERO);
	dev.SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
	// Two overlapping volumes should darken the receiver only once.
	if (!volume() || !volume() || !stencil_pixel(240, 2) || !stencil_pixel(400, 2))
		return false;
	dev.SetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_DECR);
	dev.SetRenderState(D3DRS_CULLMODE, D3DCULL_CW);
	if (!volume() || !volume() || !stencil_pixel(240, 0) || !stencil_pixel(400, 2) ||
	    !pixel("volume leaves RGB intact", 400, 240, 0xff00ff)) return false;

	// The sample's silhouettes also count down from zero. Saturating math
	// would make those shadows disappear.
	if (!volume() || !stencil_pixel(240, 255)) return false;
	dev.SetRenderState(D3DRS_CULLMODE, D3DCULL_CCW);
	dev.SetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_INCR);
	if (!volume() || !stencil_pixel(240, 0) || !stencil_pixel(400, 3)) return false;
	dev.SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
	dev.SetRenderState(D3DRS_ZENABLE, FALSE);
	dev.SetRenderState(D3DRS_STENCILFUNC, D3DCMP_LESSEQUAL);
	dev.SetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
	dev.SetRenderState(D3DRS_STENCILWRITEMASK, 0);
	dev.SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
	dev.SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	const VtxTL screen[] = {
	    {-0.5f, 479.5f, 0, 1, 0x80000000}, {-0.5f, -0.5f, 0, 1, 0x80000000},
	    {639.5f, -0.5f, 0, 1, 0x80000000}, {639.5f, 479.5f, 0, 1, 0x80000000},
	};
	if (dev.SetVertexShader(RS2_FVF_TL) != S_OK ||
	    dev.DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 2, screen, sizeof(VtxTL)) != S_OK ||
	    !pixel("sunlit", 240, 240, 0xff00ff) || !pixel("shadow", 400, 240, 0x7f007f))
		return false;
	dev.SetRenderState(D3DRS_ZENABLE, TRUE);
	dev.SetRenderState(D3DRS_STENCILENABLE, FALSE);
	dev.SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
	return dev.Clear(0, nullptr, D3DCLEAR_STENCIL, 0, 1, 7) == S_OK && stencil_pixel(240, 7) &&
	       dev.Clear(0, nullptr, D3DCLEAR_STENCIL, 0, 1, 0) == S_OK && stencil_pixel(400, 0) &&
	       draw_triangle(dev, 0.75f, 0xff00ffff) && pixel("depth retained", 370, 240, 0x7f007f) &&
	       draw_triangle(dev, 0.4f, 0xff00ffff) && pixel("stencil off", 370, 240, 0x00ffff);
}

bool split_viewports(IDirect3DDevice8 &dev) {
	const D3DVIEWPORT8 top_right = {320, 0, 320, 240, 0, 1};
	const D3DVIEWPORT8 full = {0, 0, kWidth, kHeight, 0, 1};
	const DWORD flags = D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL;
	return dev.SetViewport(&full) == S_OK &&
	       dev.Clear(0, nullptr, flags, 0xff334455, 0.25f, 1) == S_OK &&
	       dev.SetViewport(&top_right) == S_OK &&
	       dev.Clear(0, nullptr, flags, 0xffabcdef, 1, 2) == S_OK &&
	       pixel("left eye preserved", 319, 239, 0x334455) &&
	       pixel("bottom preserved", 320, 240, 0x334455) &&
	       pixel("top right cleared", 320, 239, 0xabcdef) &&
	       stencil_pixel(319, 1) && stencil_pixel(320, 2) &&
	       dev.SetViewport(&full) == S_OK && draw_triangle(dev, 0.5f, 0xff777777) &&
	       pixel("left depth preserved", 319, 239, 0x334455) &&
	       pixel("right depth cleared", 320, 239, 0x777777) &&
	       dev.Clear(0, nullptr, flags, 0xff001122, 1, 0) == S_OK &&
	       pixel("full clear restored", 40, 360, 0x001122);
}

bool run() {
	rs2_ffp_state_reset();
	Rs2FfpWindowHandle window = nullptr;
	if (!rs2_ffp_window_create(kWidth, kHeight, "rs2_ffp_smoke", &window) ||
	    !window) {
		std::fprintf(stderr, "rs2_ffp_smoke: window create failed\n");
		return false;
	}

	IDirect3DDevice8 dev;
	const D3DVIEWPORT8 vp = {0, 0, kWidth, kHeight, 0.0f, 1.0f};
	if (dev.SetViewport(&vp) != S_OK || !link_programs() || !depth_and_color(dev) ||
	    !textured_pixels(dev) || !lighting_and_fog(dev) || !shadow_volume(dev) ||
	    !split_viewports(dev)) {
		std::fprintf(stderr, "rs2_ffp_smoke: rendering failed\n");
		rs2_ffp_window_destroy(window);
		return false;
	}

	if (dev.Present(nullptr, nullptr, nullptr, nullptr) != S_OK) {
		std::fprintf(stderr, "rs2_ffp_smoke: Present failed\n");
		rs2_ffp_window_destroy(window);
		return false;
	}

	if (!rs2_ffp_window_destroy(window) || rs2_ffp_window_current() != nullptr) {
		std::fprintf(stderr, "rs2_ffp_smoke: destroy failed\n");
		return false;
	}
	return true;
}

}  // namespace

int main() {
	// A second context must not reuse GL object names from the first.
	return run() && run() ? 0 : 1;
}
