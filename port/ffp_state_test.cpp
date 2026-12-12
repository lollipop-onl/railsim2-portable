// M3 core FFP state shadow / shader-key self-test (#80).

#include "ffp_fvf.h"
#include "ffp_state.h"

#include <d3dx8.h>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>

// Sizes alone would not catch a reorder: Diffuse / Ambient / Specular /
// Emissive are all D3DCOLORVALUE, so swapping two of them keeps sizeof equal
// and leaves the rs2_ffp_set_material memcpy writing each colour into the
// wrong Rs2FfpMaterial field.
static_assert(sizeof(Rs2FfpMaterial) == sizeof(D3DMATERIAL8),
              "Rs2FfpMaterial is the same size as D3DMATERIAL8");
static_assert(offsetof(Rs2FfpMaterial, diffuse) == offsetof(D3DMATERIAL8, Diffuse),
              "Rs2FfpMaterial::diffuse lands on D3DMATERIAL8::Diffuse");
static_assert(offsetof(Rs2FfpMaterial, ambient) == offsetof(D3DMATERIAL8, Ambient),
              "Rs2FfpMaterial::ambient lands on D3DMATERIAL8::Ambient");
static_assert(offsetof(Rs2FfpMaterial, specular) == offsetof(D3DMATERIAL8, Specular),
              "Rs2FfpMaterial::specular lands on D3DMATERIAL8::Specular");
static_assert(offsetof(Rs2FfpMaterial, emissive) == offsetof(D3DMATERIAL8, Emissive),
              "Rs2FfpMaterial::emissive lands on D3DMATERIAL8::Emissive");
static_assert(offsetof(Rs2FfpMaterial, power) == offsetof(D3DMATERIAL8, Power),
              "Rs2FfpMaterial::power lands on D3DMATERIAL8::Power");

// rs2_ffp_set_transform copies a D3DXMATRIX into one of the snapshot's
// float[16] slots as bytes. Offsets need no assert here -- _11 ... _44 name
// their own positions, so nobody has a reason to reorder them -- but gaining or
// losing a member would leave the copy moving a different number of floats than
// the game wrote.
static_assert(sizeof(D3DXMATRIX) == 16 * sizeof(float),
              "D3DXMATRIX is exactly sixteen floats and nothing else");
static_assert(sizeof(Rs2FfpSnapshot::world) == sizeof(D3DXMATRIX),
              "a snapshot transform slot holds one whole D3DXMATRIX");

namespace {

using Color = std::uint32_t;

struct VtxTL {
	float x, y, z, rhw;
	Color d;
};

static_assert(sizeof(VtxTL) == 20, "Win32 D3DCOLOR packing");

const DWORD kFvfs[] = {RS2_FVF_TL, RS2_FVF_TLX, RS2_FVF_L,  RS2_FVF_LX,
                       RS2_FVF_LX2, RS2_FVF_N,   RS2_FVF_NX, RS2_FVF_NX2, RS2_FVF_S};

bool expect(bool ok, const char *label) {
	if (!ok) std::fprintf(stderr, "self-test: %s\n", label);
	return ok;
}

bool defaults_ok() {
	rs2_ffp_state_reset();
	const Rs2FfpSnapshot *s = rs2_ffp_state_get();
	if (!expect(s != nullptr, "snapshot")) return false;
	if (!expect(s->rs.lighting == TRUE && s->rs.ambient == 0xff808080u &&
	                s->rs.specular == TRUE && s->rs.shademode == D3DSHADE_GOURAUD &&
	                s->rs.cullmode == D3DCULL_CCW && s->rs.normalize == TRUE &&
	                s->rs.zenable == TRUE && s->rs.zwrite == TRUE &&
	                s->rs.zfunc == D3DCMP_LESSEQUAL && s->rs.alphatest == FALSE &&
	                s->rs.alphablend == TRUE && s->rs.srcblend == D3DBLEND_SRCALPHA &&
	                s->rs.destblend == D3DBLEND_INVSRCALPHA &&
	                s->rs.fogenable == FALSE,
	            "InitRenderState rs"))
		return false;
	if (!expect(s->stage[0].colorop == D3DTOP_MODULATE &&
	                s->stage[0].colorarg1 == D3DTA_TEXTURE &&
	                s->stage[0].colorarg2 == D3DTA_DIFFUSE &&
	                s->stage[0].alphaop == D3DTOP_MODULATE &&
	                s->stage[0].magfilter == D3DTEXF_POINT &&
	                s->stage[1].colorop == D3DTOP_DISABLE &&
	                s->stage[1].texcoordindex == D3DTSS_TCI_PASSTHRU,
	            "InitRenderState tss"))
		return false;

	DWORD lighting = 0;
	if (!expect(rs2_ffp_get_render_state(D3DRS_LIGHTING, &lighting) == S_OK &&
	                lighting == TRUE,
	            "get lighting"))
		return false;
	return true;
}

bool hook_and_unknown_ok() {
	rs2_ffp_state_reset();
	IDirect3DDevice8 dev;
	if (!expect(dev.SetRenderState(D3DRS_LIGHTING, FALSE) == S_OK, "hook set rs"))
		return false;
	DWORD lighting = TRUE;
	if (!expect(dev.GetRenderState(D3DRS_LIGHTING, &lighting) == S_OK &&
	                lighting == FALSE,
	            "hook get rs"))
		return false;
	if (!expect(dev.SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_MODULATE) ==
	                S_OK,
	            "hook tss"))
		return false;

	if (!expect(dev.SetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_MODULATE) !=
	                S_OK,
	            "stage 2 unknown"))
		return false;
	if (!expect(rs2_ffp_set_render_state(static_cast<D3DRENDERSTATETYPE>(999), 0) !=
	                S_OK,
	            "unknown D3DRS"))
		return false;
	return true;
}

bool directional_light_ok() {
	rs2_ffp_state_reset();
	IDirect3DDevice8 dev;
	const auto &sun = rs2_ffp_state_get()->light;
	const auto key = rs2_ffp_shader_key(RS2_FVF_NX);
	D3DLIGHT8 light{};
	light.Type = D3DLIGHT_DIRECTIONAL;
	light.Direction = D3DVECTOR(3, -4, 0);
	light.Diffuse = {0.1f, 0.2f, 0.3f, 1};
	light.Ambient = {0.4f, 0.5f, 0.6f, 1};
	light.Specular = {0.7f, 0.8f, 0.9f, 1};
	if (!expect(dev.SetLight(0, &light) == S_OK && !sun.enabled &&
	                dev.LightEnable(0, TRUE) == S_OK && sun.enabled &&
	                sun.to_light[0] == -0.6f && sun.to_light[1] == 0.8f &&
	                sun.diffuse[0] == 0.1f && sun.ambient[1] == 0.5f && sun.specular[2] == 0.9f,
	            "SetLight normalizes the direction towards the sun and copies each color"))
		return false;
	light.Direction = D3DVECTOR();
	if (!expect(FAILED(dev.SetLight(0, &light)) && FAILED(dev.SetLight(0, nullptr)) &&
	                FAILED(dev.LightEnable(1, FALSE)) && sun.enabled && sun.to_light[0] == -0.6f,
	            "invalid light leaves slot zero intact"))
		return false;
	if (!expect(dev.LightEnable(0, FALSE) == S_OK && !sun.enabled &&
	                dev.LightEnable(0, TRUE) == S_OK && sun.diffuse[2] == 0.3f &&
	                rs2_ffp_shader_key(RS2_FVF_NX) == key,
	            "light changes preserve uniforms and reuse the program"))
		return false;
	rs2_ffp_state_reset();
	return expect(!sun.enabled && sun.ambient[1] == 0, "reset clears the scene light");
}

bool key_toggles_ok() {
	rs2_ffp_state_reset();
	const std::uint64_t base = rs2_ffp_shader_key(RS2_FVF_NX);
	if (!expect(base != 0, "base key")) return false;
	if (!expect(rs2_ffp_shader_key(RS2_FVF_NX) == base, "key stable")) return false;
	if (!expect(rs2_ffp_shader_key(0) == 0, "unknown FVF rejected")) return false;

	if (!expect(rs2_ffp_set_render_state(D3DRS_LIGHTING, FALSE) == S_OK,
	            "lighting off"))
		return false;
	const std::uint64_t lit_off = rs2_ffp_shader_key(RS2_FVF_NX);
	if (!expect(lit_off != base && lit_off != 0, "lighting changes key")) return false;

	rs2_ffp_state_reset();
	if (!expect(rs2_ffp_set_render_state(D3DRS_ALPHATESTENABLE, TRUE) == S_OK &&
	                rs2_ffp_set_render_state(D3DRS_ALPHAFUNC, D3DCMP_GREATER) ==
	                    S_OK &&
	                rs2_ffp_set_render_state(D3DRS_ALPHAREF, 0) == S_OK,
	            "alpha test"))
		return false;
	const std::uint64_t atest = rs2_ffp_shader_key(RS2_FVF_NX);
	if (!expect(atest != base && atest != lit_off, "alpha test changes key"))
		return false;

	rs2_ffp_state_reset();
	if (!expect(rs2_ffp_set_texture_stage_state(1, D3DTSS_COLOROP,
	                                               D3DTOP_MODULATE) == S_OK &&
	                rs2_ffp_set_texture_stage_state(1, D3DTSS_COLORARG1,
	                                               D3DTA_TEXTURE) == S_OK &&
	                rs2_ffp_set_texture_stage_state(1, D3DTSS_COLORARG2,
	                                               D3DTA_CURRENT) == S_OK &&
	                rs2_ffp_set_texture_stage_state(
	                    1, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2) == S_OK &&
	                rs2_ffp_set_texture_stage_state(
	                    1, D3DTSS_TEXCOORDINDEX, D3DTSS_TCI_CAMERASPACENORMAL) ==
	                    S_OK,
	            "env stage"))
		return false;
	const std::uint64_t env = rs2_ffp_shader_key(RS2_FVF_NX);
	if (!expect(env != base && env != atest, "env-map changes key")) return false;

	// TCI/env-map must fork the key by itself, not only via COLOROP/args.
	rs2_ffp_state_reset();
	if (!expect(rs2_ffp_set_texture_stage_state(
	                1, D3DTSS_TEXCOORDINDEX, D3DTSS_TCI_CAMERASPACENORMAL) == S_OK,
	            "tci only"))
		return false;
	const std::uint64_t tci = rs2_ffp_shader_key(RS2_FVF_NX);
	if (!expect(tci != base && tci != 0, "TCI changes key")) return false;

	// Ambient is a uniform; it must not fork the shader variant key.
	rs2_ffp_state_reset();
	if (!expect(rs2_ffp_set_render_state(D3DRS_AMBIENT, 0xff112233u) == S_OK,
	            "ambient"))
		return false;
	if (!expect(rs2_ffp_shader_key(RS2_FVF_NX) == base, "ambient not in key"))
		return false;

	rs2_ffp_state_reset();
	if (!expect(rs2_ffp_set_render_state(D3DRS_ALPHAREF, 0x80) == S_OK,
	            "alpharef"))
		return false;
	if (!expect(rs2_ffp_shader_key(RS2_FVF_NX) == base, "alpharef not in key"))
		return false;
	return true;
}

bool fvf_keys_ok() {
	rs2_ffp_state_reset();
	std::uint64_t keys[std::size(kFvfs)];
	for (std::size_t i = 0; i < std::size(kFvfs); ++i) {
		keys[i] = rs2_ffp_shader_key(kFvfs[i]);
		if (!expect(keys[i] != 0, "fvf key")) return false;
		if (!expect(rs2_ffp_shader_key(kFvfs[i]) == keys[i], "fvf key stable"))
			return false;
	}
	for (std::size_t i = 0; i < std::size(kFvfs); ++i) {
		for (std::size_t j = i + 1; j < std::size(kFvfs); ++j) {
			if (!expect(keys[i] != keys[j], "fvf keys distinct")) return false;
		}
	}
	return true;
}

bool up_snapshot_ok() {
	rs2_ffp_state_reset();
	rs2_ffp_up_reset();
	VtxTL verts[2] = {{0, 0, 0, 1, 0xFFFFFFFFu}, {10, 5, 0, 1, 0xFF00FF00u}};

	if (!expect(rs2_ffp_set_fvf(RS2_FVF_TL) == S_OK, "set FVF_TL")) return false;
	if (!expect(rs2_ffp_set_render_state(D3DRS_LIGHTING, FALSE) == S_OK,
	            "up lighting"))
		return false;
	const std::uint64_t want = rs2_ffp_shader_key(RS2_FVF_TL);
	if (!expect(rs2_ffp_draw_primitive_up(D3DPT_LINELIST, 1, verts, sizeof(VtxTL)) ==
	                S_OK,
	            "up record"))
		return false;

	const Rs2FfpUpRecord *rec = rs2_ffp_up_last();
	if (!expect(rec != nullptr && rec->shader_key == want && want != 0,
	            "up holds key"))
		return false;

	if (!expect(rs2_ffp_set_render_state(D3DRS_LIGHTING, TRUE) == S_OK,
	            "lighting restore"))
		return false;
	if (!expect(rec->shader_key == want && rec->shader_key !=
	                                          rs2_ffp_shader_key(RS2_FVF_TL),
	            "up key frozen"))
		return false;
	return true;
}

bool identity16(const float *m) {
	for (int i = 0; i < 16; ++i) {
		const float want = (i % 5 == 0) ? 1.0f : 0.0f;
		if (m[i] != want) return false;
	}
	return true;
}

bool transform_shadow_ok() {
	rs2_ffp_state_reset();
	const Rs2FfpSnapshot *s = rs2_ffp_state_get();
	if (!expect(s != nullptr, "snapshot xform")) return false;
	if (!expect(identity16(s->world) && identity16(s->view) && identity16(s->proj) &&
	                identity16(s->tex0) && identity16(s->tex1),
	            "identity matrices"))
		return false;
	if (!expect(s->viewport.Width == 0 && s->viewport.MaxZ == 1.0f,
	            "default viewport"))
		return false;
	if (!expect(s->material.diffuse[0] == 1.0f && s->material.ambient[3] == 1.0f,
	            "default material"))
		return false;

	float world[16] = {};
	world[0] = 2.0f;
	world[5] = 3.0f;
	world[10] = 4.0f;
	world[15] = 1.0f;
	world[12] = 9.0f;
	if (!expect(rs2_ffp_set_transform(D3DTS_WORLD, world) == S_OK, "set world"))
		return false;
	if (!expect(s->world[0] == 2.0f && s->world[5] == 3.0f && s->world[12] == 9.0f &&
	                s->world[15] == 1.0f,
	            "world shadow"))
		return false;
	if (!expect(identity16(s->view), "view untouched")) return false;

	IDirect3DDevice8 dev;
	float view[16] = {};
	view[0] = view[5] = view[10] = view[15] = 1.0f;
	view[13] = 7.0f;
	if (!expect(dev.SetTransform(D3DTS_VIEW, view) == S_OK, "hook view")) return false;
	if (!expect(s->view[13] == 7.0f, "view shadow")) return false;

	float proj[16] = {};
	proj[0] = proj[5] = proj[10] = proj[15] = 1.0f;
	proj[11] = -1.0f;
	if (!expect(dev.SetTransform(D3DTS_PROJECTION, proj) == S_OK, "hook proj"))
		return false;
	if (!expect(s->proj[11] == -1.0f, "proj shadow")) return false;

	float tex0[16] = {};
	tex0[0] = tex0[5] = tex0[10] = tex0[15] = 1.0f;
	tex0[12] = 0.25f;
	if (!expect(dev.SetTransform(D3DTS_TEXTURE0, tex0) == S_OK, "hook tex0"))
		return false;
	float tex1[16] = {};
	tex1[0] = tex1[5] = tex1[10] = tex1[15] = 1.0f;
	tex1[13] = 0.5f;
	if (!expect(dev.SetTransform(D3DTS_TEXTURE1, tex1) == S_OK, "hook tex1"))
		return false;
	if (!expect(s->tex0[12] == 0.25f && s->tex1[13] == 0.5f, "tex shadow"))
		return false;

	if (!expect(rs2_ffp_set_transform(static_cast<D3DTRANSFORMSTATETYPE>(99),
	                                  world) == E_FAIL,
	            "unknown D3DTS"))
		return false;
	if (!expect(rs2_ffp_set_transform(D3DTS_WORLD, nullptr) == E_FAIL, "null matrix"))
		return false;
	if (!expect(s->world[12] == 9.0f, "unknown leaves world")) return false;

	D3DVIEWPORT8 vp{};
	vp.X = 10;
	vp.Y = 20;
	vp.Width = 320;
	vp.Height = 240;
	vp.MinZ = 0.0f;
	vp.MaxZ = 1.0f;
	if (!expect(dev.SetViewport(&vp) == S_OK, "hook viewport")) return false;
	if (!expect(s->viewport.X == 10 && s->viewport.Y == 20 && s->viewport.Width == 320 &&
	                s->viewport.Height == 240,
	            "viewport shadow"))
		return false;
	if (!expect(rs2_ffp_set_viewport(nullptr) == E_FAIL, "null viewport")) return false;

	Rs2FfpMaterial mat{};
	mat.diffuse[0] = 0.1f;
	mat.diffuse[1] = 0.2f;
	mat.diffuse[2] = 0.3f;
	mat.diffuse[3] = 1.0f;
	mat.ambient[0] = 0.4f;
	mat.power = 16.0f;
	if (!expect(dev.SetMaterial(&mat) == S_OK, "hook material")) return false;
	if (!expect(s->material.diffuse[1] == 0.2f && s->material.ambient[0] == 0.4f &&
	                s->material.power == 16.0f,
	            "material shadow"))
		return false;
	if (!expect(rs2_ffp_set_material(nullptr) == E_FAIL, "null material")) return false;

	rs2_ffp_state_reset();
	if (!expect(identity16(s->world) && s->viewport.Width == 0 &&
	                s->material.diffuse[0] == 1.0f,
	            "reset xform"))
		return false;
	return true;
}

bool raster_of_current(unsigned w, unsigned h, Rs2FfpRaster *r) {
	const Rs2FfpSnapshot *s = rs2_ffp_state_get();
	return rs2_ffp_raster_state(s->rs, s->viewport, w, h, r);
}

bool raster_defaults_ok() {
	rs2_ffp_state_reset();
	Rs2FfpRaster r{};
	if (!expect(raster_of_current(640, 480, &r), "InitRenderState maps to GL raster"))
		return false;
	if (!expect(r.depth_test && r.depth_func == RS2_FFP_DEPTH_LEQUAL && r.depth_write,
	            "default depth is test LEQUAL with writes"))
		return false;
	if (!expect(r.blend && r.blend_src == RS2_FFP_BLEND_SRC_ALPHA &&
	                r.blend_dst == RS2_FFP_BLEND_ONE_MINUS_SRC_ALPHA,
	            "default blend is SRCALPHA / INVSRCALPHA"))
		return false;
	if (!expect(r.cull && r.cull_face == RS2_FFP_FACE_BACK &&
	                r.front_face == RS2_FFP_WINDING_CW,
	            "default CCW cull keeps clockwise fronts and drops the backs"))
		return false;
	if (!expect(r.d3d_x == 0 && r.d3d_y == 0 && r.width == 640 && r.height == 480 &&
	                r.gl_x == 0 && r.gl_y == 0,
	            "a viewport never set covers the whole render target"))
		return false;
	if (!expect(r.depth_near == 0.0f && r.depth_far == 1.0f,
	            "a viewport never set has depth range 0..1"))
		return false;
	return true;
}

bool raster_cull_ok() {
	rs2_ffp_state_reset();
	Rs2FfpRaster r{};
	if (!expect(rs2_ffp_set_render_state(D3DRS_CULLMODE, D3DCULL_NONE) == S_OK &&
	                raster_of_current(640, 480, &r) && !r.cull,
	            "D3DCULL_NONE draws both windings"))
		return false;
	if (!expect(rs2_ffp_set_render_state(D3DRS_CULLMODE, D3DCULL_CW) == S_OK &&
	                raster_of_current(640, 480, &r) && r.cull &&
	                r.cull_face == RS2_FFP_FACE_FRONT &&
	                r.front_face == RS2_FFP_WINDING_CW,
	            "D3DCULL_CW drops the clockwise fronts (shadow volume back pass)"))
		return false;
	if (!expect(rs2_ffp_set_render_state(D3DRS_CULLMODE, 0) == S_OK &&
	                !raster_of_current(640, 480, &r),
	            "a cull mode outside NONE / CW / CCW fails"))
		return false;
	return true;
}

bool raster_depth_ok() {
	rs2_ffp_state_reset();
	Rs2FfpRaster r{};
	if (!expect(rs2_ffp_set_render_state(D3DRS_ZFUNC, D3DCMP_ALWAYS) == S_OK &&
	                raster_of_current(640, 480, &r) && r.depth_test &&
	                r.depth_func == RS2_FFP_DEPTH_ALWAYS,
	            "decal ZFUNC ALWAYS keeps the depth test on with GL_ALWAYS"))
		return false;
	if (!expect(rs2_ffp_set_render_state(D3DRS_ZWRITEENABLE, FALSE) == S_OK &&
	                raster_of_current(640, 480, &r) && !r.depth_write,
	            "ZWRITEENABLE FALSE masks depth writes"))
		return false;
	if (!expect(rs2_ffp_set_render_state(D3DRS_ZFUNC, D3DCMP_GREATER) == S_OK &&
	                !raster_of_current(640, 480, &r),
	            "a depth func outside LESSEQUAL / ALWAYS fails while Z is on"))
		return false;
	if (!expect(rs2_ffp_set_render_state(D3DRS_ZENABLE, FALSE) == S_OK &&
	                raster_of_current(640, 480, &r) && !r.depth_test,
	            "ZENABLE FALSE turns the depth test off whatever ZFUNC holds"))
		return false;
	return true;
}

bool raster_stencil_ok() {
	rs2_ffp_state_reset();
	IDirect3DDevice8 dev;
	Rs2FfpRaster r{};
	const auto key = rs2_ffp_shader_key(RS2_FVF_S);
	const struct { DWORD type, initial, value; } settings[] = {
	    {D3DRS_STENCILENABLE, FALSE, TRUE},
	    {D3DRS_STENCILFUNC, D3DCMP_ALWAYS, D3DCMP_LESSEQUAL},
	    {D3DRS_STENCILREF, 0, 1},
	    {D3DRS_STENCILMASK, 0xffffffffu, 0x0f},
	    {D3DRS_STENCILWRITEMASK, 0xffffffffu, 0xf0},
	    {D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP, D3DSTENCILOP_REPLACE},
	    {D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP, D3DSTENCILOP_DECR},
	    {D3DRS_STENCILPASS, D3DSTENCILOP_KEEP, D3DSTENCILOP_INCR},
	};
	for (const auto &entry : settings) {
		DWORD value{};
		if (!expect(dev.GetRenderState(entry.type, &value) == S_OK && value == entry.initial &&
		                dev.SetRenderState(entry.type, entry.value) == S_OK, "stencil defaults"))
			return false;
	}
	for (const auto &entry : settings) {
		DWORD value{};
		if (!expect(dev.GetRenderState(entry.type, &value) == S_OK && value == entry.value,
		            "independent stencil state")) return false;
	}
	if (!expect(raster_of_current(640, 480, &r) && r.stencil_test &&
	                r.stencil_func == RS2_FFP_DEPTH_LEQUAL && r.stencil_ref == 1 &&
	                r.stencil_mask == 0x0f && r.stencil_write_mask == 0xf0 &&
	                r.stencil_fail == RS2_FFP_STENCIL_REPLACE &&
	                r.stencil_zfail == RS2_FFP_STENCIL_DECR_WRAP &&
	                r.stencil_pass == RS2_FFP_STENCIL_INCR_WRAP &&
	                key == rs2_ffp_shader_key(RS2_FVF_S),
	            "stencil operates at rasterization without another shader")) return false;
	if (!expect(dev.SetRenderState(D3DRS_STENCILPASS, 99) == S_OK &&
	                !raster_of_current(640, 480, &r), "unsupported stencil operation")) return false;
	return expect(dev.SetRenderState(D3DRS_STENCILENABLE, FALSE) == S_OK &&
	                  raster_of_current(640, 480, &r) && !r.stencil_test,
	              "disabled stencil does not affect later draws");
}

bool raster_blend_ok() {
	rs2_ffp_state_reset();
	Rs2FfpRaster r{};
	if (!expect(rs2_ffp_set_render_state(D3DRS_DESTBLEND, D3DBLEND_ONE) == S_OK &&
	                raster_of_current(640, 480, &r) && r.blend &&
	                r.blend_src == RS2_FFP_BLEND_SRC_ALPHA &&
	                r.blend_dst == RS2_FFP_BLEND_ONE,
	            "devBLEND_ADD2 is SRCALPHA / ONE"))
		return false;
	if (!expect(rs2_ffp_set_render_state(D3DRS_SRCBLEND, D3DBLEND_ZERO) == S_OK &&
	                raster_of_current(640, 480, &r) &&
	                r.blend_src == RS2_FFP_BLEND_ZERO && r.blend_dst == RS2_FFP_BLEND_ONE,
	            "the shadow volume's ZERO / ONE maps through"))
		return false;
	if (!expect(rs2_ffp_set_render_state(D3DRS_SRCBLEND, D3DBLEND_DESTCOLOR) == S_OK &&
	                !raster_of_current(640, 480, &r),
	            "a blend factor outside the inventory fails while blending"))
		return false;
	if (!expect(rs2_ffp_set_render_state(D3DRS_ALPHABLENDENABLE, FALSE) == S_OK &&
	                raster_of_current(640, 480, &r) && !r.blend,
	            "ALPHABLENDENABLE FALSE turns blending off whatever the factors hold"))
		return false;
	return true;
}

bool raster_viewport_ok() {
	rs2_ffp_state_reset();
	D3DVIEWPORT8 vp{};
	vp.X = 10;
	vp.Y = 20;
	vp.Width = 320;
	vp.Height = 240;
	vp.MinZ = 0.25f;
	vp.MaxZ = 0.75f;
	if (!expect(rs2_ffp_set_viewport(&vp) == S_OK, "set viewport")) return false;
	Rs2FfpRaster r{};
	if (!expect(raster_of_current(640, 480, &r), "viewport maps")) return false;
	if (!expect(r.d3d_x == 10 && r.d3d_y == 20 && r.width == 320 && r.height == 240,
	            "the D3D rectangle stays top-left based for u_viewport"))
		return false;
	if (!expect(r.gl_x == 10 && r.gl_y == 480 - (20 + 240),
	            "the GL rectangle measures y from the target's bottom edge"))
		return false;
	if (!expect(r.depth_near == 0.25f && r.depth_far == 0.75f,
	            "MinZ / MaxZ become the depth range"))
		return false;
	if (!expect(!rs2_ffp_raster_state(rs2_ffp_state_get()->rs, vp, 0, 480, &r) &&
	                !rs2_ffp_raster_state(rs2_ffp_state_get()->rs, vp, 640, 0, &r),
	            "an empty render target fails"))
		return false;
	return true;
}

int self_test() {
	if (!defaults_ok()) return 1;
	if (!hook_and_unknown_ok()) return 1;
	if (!directional_light_ok()) return 1;
	if (!key_toggles_ok()) return 1;
	if (!fvf_keys_ok()) return 1;
	if (!up_snapshot_ok()) return 1;
	if (!transform_shadow_ok()) return 1;
	if (!raster_defaults_ok()) return 1;
	if (!raster_cull_ok()) return 1;
	if (!raster_depth_ok()) return 1;
	if (!raster_stencil_ok()) return 1;
	if (!raster_blend_ok()) return 1;
	if (!raster_viewport_ok()) return 1;
	return 0;
}

}  // namespace

int main(int argc, char **argv) {
	if (argc == 2 && std::strcmp(argv[1], "--self-test") == 0) return self_test();
	std::fprintf(stderr, "usage: %s --self-test\n", argv[0]);
	return 2;
}
