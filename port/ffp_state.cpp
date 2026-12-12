// M3 core render-state shadow. Unknown / deferred states fail loudly.

#include "ffp_state.h"

#include "ffp_fvf.h"

#include <d3dx8.h>

#include <cmath>
#include <cstdio>
#include <cstring>

namespace {

Rs2FfpSnapshot g_snap{};

void apply_init_defaults(Rs2FfpSnapshot *s) {
	s->rs.lighting = TRUE;
	s->rs.ambient = 0xff808080u;
	s->rs.specular = TRUE;
	s->rs.cullmode = D3DCULL_CCW;
	s->rs.shademode = D3DSHADE_GOURAUD;
	s->rs.normalize = TRUE;
	s->rs.zenable = TRUE;
	s->rs.zwrite = TRUE;
	s->rs.zfunc = D3DCMP_LESSEQUAL;
	s->rs.stencilenable = FALSE;
	s->rs.stencilfunc = D3DCMP_ALWAYS;
	s->rs.stencilref = 0;
	s->rs.stencilmask = s->rs.stencilwritemask = 0xffffffffu;
	s->rs.stencilfail = s->rs.stencilzfail = s->rs.stencilpass = D3DSTENCILOP_KEEP;
	s->rs.alphatest = FALSE;
	s->rs.alphafunc = D3DCMP_ALWAYS;
	s->rs.alpharef = 0;
	s->rs.alphablend = TRUE;
	s->rs.srcblend = D3DBLEND_SRCALPHA;
	s->rs.destblend = D3DBLEND_INVSRCALPHA;
	s->rs.diffuse_src = D3DMCS_COLOR1;
	s->rs.ambient_src = D3DMCS_MATERIAL;
	s->rs.fogenable = FALSE;
	s->rs.fogcolor = 0;
	s->rs.fogvertexmode = D3DFOG_NONE;
	s->rs.fogtablemode = D3DFOG_NONE;
	s->rs.fogstart = 0;
	s->rs.fogend = 0;

	for (int i = 0; i < 2; ++i) {
		Rs2FfpTexStage &st = s->stage[i];
		st.colorop = (i == 0) ? D3DTOP_MODULATE : D3DTOP_DISABLE;
		st.colorarg1 = D3DTA_TEXTURE;
		st.colorarg2 = (i == 0) ? D3DTA_DIFFUSE : D3DTA_CURRENT;
		st.alphaop = (i == 0) ? D3DTOP_MODULATE : D3DTOP_DISABLE;
		st.alphaarg1 = D3DTA_TEXTURE;
		st.alphaarg2 = (i == 0) ? D3DTA_DIFFUSE : D3DTA_CURRENT;
		st.magfilter = D3DTEXF_POINT;
		st.minfilter = D3DTEXF_POINT;
		st.mipfilter = D3DTEXF_POINT;
		st.addressu = D3DTADDRESS_WRAP;
		st.addressv = D3DTADDRESS_WRAP;
		st.textransform = D3DTTFF_DISABLE;
		st.texcoordindex = D3DTSS_TCI_PASSTHRU;
	}

	const auto identity = [](float *m) {
		std::memset(m, 0, 16 * sizeof(float));
		m[0] = m[5] = m[10] = m[15] = 1.0f;
	};
	identity(s->world);
	identity(s->view);
	identity(s->proj);
	identity(s->tex0);
	identity(s->tex1);

	s->viewport.X = 0;
	s->viewport.Y = 0;
	s->viewport.Width = 0;
	s->viewport.Height = 0;
	s->viewport.MinZ = 0.0f;
	s->viewport.MaxZ = 1.0f;

	std::memset(&s->material, 0, sizeof(s->material));
	s->material.diffuse[0] = s->material.diffuse[1] = s->material.diffuse[2] =
	    s->material.diffuse[3] = 1.0f;
	s->material.ambient[0] = s->material.ambient[1] = s->material.ambient[2] =
	    s->material.ambient[3] = 1.0f;
	s->light = {};
}

struct InitOnce {
	InitOnce() { apply_init_defaults(&g_snap); }
};

const InitOnce kInit;

HRESULT unknown_fail(const char *what, unsigned long v) {
#ifndef NDEBUG
	std::fprintf(stderr, "ffp_state: unknown %s 0x%lx\n", what, v);
#else
	(void)what;
	(void)v;
#endif
	return E_FAIL;
}

unsigned fvf_index(DWORD fvf) {
	switch (fvf) {
	case RS2_FVF_TL:
		return 0;
	case RS2_FVF_TLX:
		return 1;
	case RS2_FVF_L:
		return 2;
	case RS2_FVF_LX:
		return 3;
	case RS2_FVF_LX2:
		return 4;
	case RS2_FVF_N:
		return 5;
	case RS2_FVF_NX:
		return 6;
	case RS2_FVF_NX2:
		return 7;
	case RS2_FVF_S:
		return 8;
	default:
		return 0xF;
	}
}

bool compare_func(DWORD cmp, Rs2FfpDepthFunc *out) {
	switch (cmp) {
	case D3DCMP_LESSEQUAL:
		*out = RS2_FFP_DEPTH_LEQUAL;
		return true;
	case D3DCMP_ALWAYS:
		*out = RS2_FFP_DEPTH_ALWAYS;
		return true;
	default:
		return false;
	}
}

bool stencil_op(DWORD op, Rs2FfpStencilOp *out) {
	switch (op) {
	case D3DSTENCILOP_KEEP: *out = RS2_FFP_STENCIL_KEEP; return true;
	case D3DSTENCILOP_REPLACE: *out = RS2_FFP_STENCIL_REPLACE; return true;
	case D3DSTENCILOP_INCR: *out = RS2_FFP_STENCIL_INCR_WRAP; return true;
	case D3DSTENCILOP_DECR: *out = RS2_FFP_STENCIL_DECR_WRAP; return true;
	default: return false;
	}
}

bool blend_factor(DWORD blend, Rs2FfpBlendFactor *out) {
	switch (blend) {
	case D3DBLEND_ZERO:
		*out = RS2_FFP_BLEND_ZERO;
		return true;
	case D3DBLEND_ONE:
		*out = RS2_FFP_BLEND_ONE;
		return true;
	case D3DBLEND_SRCALPHA:
		*out = RS2_FFP_BLEND_SRC_ALPHA;
		return true;
	case D3DBLEND_INVSRCALPHA:
		*out = RS2_FFP_BLEND_ONE_MINUS_SRC_ALPHA;
		return true;
	default:
		return false;
	}
}

}  // namespace

bool rs2_ffp_raster_state(const Rs2FfpRs &rs, const D3DVIEWPORT8 &viewport,
                          unsigned target_w, unsigned target_h, Rs2FfpRaster *out) {
	if (!out || target_w == 0 || target_h == 0) return false;
	Rs2FfpRaster r{};

	r.depth_test = rs.zenable != FALSE;
	r.depth_func = RS2_FFP_DEPTH_LEQUAL;
	if (r.depth_test && !compare_func(rs.zfunc, &r.depth_func)) {
		(void)unknown_fail("D3DRS_ZFUNC", rs.zfunc);
		return false;
	}
	r.depth_write = rs.zwrite != FALSE;

	r.stencil_test = rs.stencilenable != FALSE;
	if (r.stencil_test) {
		if (!compare_func(rs.stencilfunc, &r.stencil_func) ||
		    !stencil_op(rs.stencilfail, &r.stencil_fail) ||
		    !stencil_op(rs.stencilzfail, &r.stencil_zfail) ||
		    !stencil_op(rs.stencilpass, &r.stencil_pass)) return false;
		r.stencil_ref = static_cast<unsigned>(rs.stencilref);
		r.stencil_mask = static_cast<unsigned>(rs.stencilmask);
		r.stencil_write_mask = static_cast<unsigned>(rs.stencilwritemask);
	}

	r.blend = rs.alphablend != FALSE;
	r.blend_src = RS2_FFP_BLEND_ONE;
	r.blend_dst = RS2_FFP_BLEND_ZERO;
	if (r.blend && (!blend_factor(rs.srcblend, &r.blend_src) ||
	                !blend_factor(rs.destblend, &r.blend_dst))) {
		(void)unknown_fail("D3DRS_SRCBLEND/DESTBLEND", (rs.srcblend << 8) | rs.destblend);
		return false;
	}

	// The GL viewport below flips y so the image lands the same way up as in
	// D3D. Winding is judged on that image, so D3D's clockwise front stays
	// clockwise in GL; flipping it here as well would cull the front faces.
	r.front_face = RS2_FFP_WINDING_CW;
	r.cull_face = RS2_FFP_FACE_BACK;
	switch (rs.cullmode) {
	case D3DCULL_NONE:
		r.cull = false;
		break;
	case D3DCULL_CCW:
		r.cull = true;
		r.cull_face = RS2_FFP_FACE_BACK;
		break;
	case D3DCULL_CW:
		r.cull = true;
		r.cull_face = RS2_FFP_FACE_FRONT;
		break;
	default:
		(void)unknown_fail("D3DRS_CULLMODE", rs.cullmode);
		return false;
	}

	if (viewport.Width == 0 || viewport.Height == 0) {
		r.d3d_x = 0;
		r.d3d_y = 0;
		r.width = target_w;
		r.height = target_h;
		r.depth_near = 0.0f;
		r.depth_far = 1.0f;
	} else {
		r.d3d_x = viewport.X;
		r.d3d_y = viewport.Y;
		r.width = viewport.Width;
		r.height = viewport.Height;
		r.depth_near = viewport.MinZ;
		r.depth_far = viewport.MaxZ;
	}
	r.gl_x = static_cast<int>(r.d3d_x);
	r.gl_y = static_cast<int>(target_h) - static_cast<int>(r.d3d_y + r.height);

	*out = r;
	return true;
}

void rs2_ffp_state_reset() { apply_init_defaults(&g_snap); }

const Rs2FfpSnapshot *rs2_ffp_state_get() { return &g_snap; }

HRESULT rs2_ffp_set_render_state(D3DRENDERSTATETYPE type, DWORD value) {
	switch (type) {
	case D3DRS_LIGHTING:
		g_snap.rs.lighting = value;
		return S_OK;
	case D3DRS_AMBIENT:
		g_snap.rs.ambient = value;
		return S_OK;
	case D3DRS_SPECULARENABLE:
		g_snap.rs.specular = value;
		return S_OK;
	case D3DRS_CULLMODE:
		g_snap.rs.cullmode = value;
		return S_OK;
	case D3DRS_SHADEMODE:
		g_snap.rs.shademode = value;
		return S_OK;
	case D3DRS_NORMALIZENORMALS:
		g_snap.rs.normalize = value;
		return S_OK;
	case D3DRS_ZENABLE:
		g_snap.rs.zenable = value;
		return S_OK;
	case D3DRS_ZWRITEENABLE:
		g_snap.rs.zwrite = value;
		return S_OK;
	case D3DRS_ZFUNC:
		g_snap.rs.zfunc = value;
		return S_OK;
	case D3DRS_STENCILENABLE:
		g_snap.rs.stencilenable = value;
		return S_OK;
	case D3DRS_STENCILFUNC:
		g_snap.rs.stencilfunc = value;
		return S_OK;
	case D3DRS_STENCILREF:
		g_snap.rs.stencilref = value;
		return S_OK;
	case D3DRS_STENCILMASK:
		g_snap.rs.stencilmask = value;
		return S_OK;
	case D3DRS_STENCILWRITEMASK:
		g_snap.rs.stencilwritemask = value;
		return S_OK;
	case D3DRS_STENCILFAIL:
		g_snap.rs.stencilfail = value;
		return S_OK;
	case D3DRS_STENCILZFAIL:
		g_snap.rs.stencilzfail = value;
		return S_OK;
	case D3DRS_STENCILPASS:
		g_snap.rs.stencilpass = value;
		return S_OK;
	case D3DRS_ALPHATESTENABLE:
		g_snap.rs.alphatest = value;
		return S_OK;
	case D3DRS_ALPHAFUNC:
		g_snap.rs.alphafunc = value;
		return S_OK;
	case D3DRS_ALPHAREF:
		g_snap.rs.alpharef = value;
		return S_OK;
	case D3DRS_ALPHABLENDENABLE:
		g_snap.rs.alphablend = value;
		return S_OK;
	case D3DRS_SRCBLEND:
		g_snap.rs.srcblend = value;
		return S_OK;
	case D3DRS_DESTBLEND:
		g_snap.rs.destblend = value;
		return S_OK;
	case D3DRS_DIFFUSEMATERIALSOURCE:
		g_snap.rs.diffuse_src = value;
		return S_OK;
	case D3DRS_AMBIENTMATERIALSOURCE:
		g_snap.rs.ambient_src = value;
		return S_OK;
	case D3DRS_FOGENABLE:
		g_snap.rs.fogenable = value;
		return S_OK;
	case D3DRS_FOGCOLOR:
		g_snap.rs.fogcolor = value;
		return S_OK;
	case D3DRS_FOGVERTEXMODE:
		g_snap.rs.fogvertexmode = value;
		return S_OK;
	case D3DRS_FOGTABLEMODE:
		g_snap.rs.fogtablemode = value;
		return S_OK;
	case D3DRS_FOGSTART:
		g_snap.rs.fogstart = value;
		return S_OK;
	case D3DRS_FOGEND:
		g_snap.rs.fogend = value;
		return S_OK;
	default:
		return unknown_fail("D3DRS", static_cast<unsigned long>(type));
	}
}

HRESULT rs2_ffp_get_render_state(D3DRENDERSTATETYPE type, DWORD *value) {
	if (!value) return E_FAIL;
	switch (type) {
	case D3DRS_LIGHTING:
		*value = g_snap.rs.lighting;
		return S_OK;
	case D3DRS_AMBIENT:
		*value = g_snap.rs.ambient;
		return S_OK;
	case D3DRS_SPECULARENABLE:
		*value = g_snap.rs.specular;
		return S_OK;
	case D3DRS_CULLMODE:
		*value = g_snap.rs.cullmode;
		return S_OK;
	case D3DRS_SHADEMODE:
		*value = g_snap.rs.shademode;
		return S_OK;
	case D3DRS_NORMALIZENORMALS:
		*value = g_snap.rs.normalize;
		return S_OK;
	case D3DRS_ZENABLE:
		*value = g_snap.rs.zenable;
		return S_OK;
	case D3DRS_ZWRITEENABLE:
		*value = g_snap.rs.zwrite;
		return S_OK;
	case D3DRS_ZFUNC:
		*value = g_snap.rs.zfunc;
		return S_OK;
	case D3DRS_STENCILENABLE:
		*value = g_snap.rs.stencilenable;
		return S_OK;
	case D3DRS_STENCILFUNC:
		*value = g_snap.rs.stencilfunc;
		return S_OK;
	case D3DRS_STENCILREF:
		*value = g_snap.rs.stencilref;
		return S_OK;
	case D3DRS_STENCILMASK:
		*value = g_snap.rs.stencilmask;
		return S_OK;
	case D3DRS_STENCILWRITEMASK:
		*value = g_snap.rs.stencilwritemask;
		return S_OK;
	case D3DRS_STENCILFAIL:
		*value = g_snap.rs.stencilfail;
		return S_OK;
	case D3DRS_STENCILZFAIL:
		*value = g_snap.rs.stencilzfail;
		return S_OK;
	case D3DRS_STENCILPASS:
		*value = g_snap.rs.stencilpass;
		return S_OK;
	case D3DRS_ALPHATESTENABLE:
		*value = g_snap.rs.alphatest;
		return S_OK;
	case D3DRS_ALPHAFUNC:
		*value = g_snap.rs.alphafunc;
		return S_OK;
	case D3DRS_ALPHAREF:
		*value = g_snap.rs.alpharef;
		return S_OK;
	case D3DRS_ALPHABLENDENABLE:
		*value = g_snap.rs.alphablend;
		return S_OK;
	case D3DRS_SRCBLEND:
		*value = g_snap.rs.srcblend;
		return S_OK;
	case D3DRS_DESTBLEND:
		*value = g_snap.rs.destblend;
		return S_OK;
	case D3DRS_DIFFUSEMATERIALSOURCE:
		*value = g_snap.rs.diffuse_src;
		return S_OK;
	case D3DRS_AMBIENTMATERIALSOURCE:
		*value = g_snap.rs.ambient_src;
		return S_OK;
	case D3DRS_FOGENABLE:
		*value = g_snap.rs.fogenable;
		return S_OK;
	case D3DRS_FOGCOLOR:
		*value = g_snap.rs.fogcolor;
		return S_OK;
	case D3DRS_FOGVERTEXMODE:
		*value = g_snap.rs.fogvertexmode;
		return S_OK;
	case D3DRS_FOGTABLEMODE:
		*value = g_snap.rs.fogtablemode;
		return S_OK;
	case D3DRS_FOGSTART:
		*value = g_snap.rs.fogstart;
		return S_OK;
	case D3DRS_FOGEND:
		*value = g_snap.rs.fogend;
		return S_OK;
	default:
		*value = 0;
		return unknown_fail("D3DRS", static_cast<unsigned long>(type));
	}
}

HRESULT rs2_ffp_set_texture_stage_state(DWORD stage, D3DTEXTURESTAGESTATETYPE type,
                                        DWORD value) {
	if (stage > 1) return unknown_fail("stage", static_cast<unsigned long>(stage));
	Rs2FfpTexStage &st = g_snap.stage[stage];
	switch (type) {
	case D3DTSS_COLOROP:
		st.colorop = value;
		return S_OK;
	case D3DTSS_COLORARG1:
		st.colorarg1 = value;
		return S_OK;
	case D3DTSS_COLORARG2:
		st.colorarg2 = value;
		return S_OK;
	case D3DTSS_ALPHAOP:
		st.alphaop = value;
		return S_OK;
	case D3DTSS_ALPHAARG1:
		st.alphaarg1 = value;
		return S_OK;
	case D3DTSS_ALPHAARG2:
		st.alphaarg2 = value;
		return S_OK;
	case D3DTSS_MAGFILTER:
		st.magfilter = value;
		return S_OK;
	case D3DTSS_MINFILTER:
		st.minfilter = value;
		return S_OK;
	case D3DTSS_MIPFILTER:
		st.mipfilter = value;
		return S_OK;
	case D3DTSS_ADDRESSU:
		st.addressu = value;
		return S_OK;
	case D3DTSS_ADDRESSV:
		st.addressv = value;
		return S_OK;
	case D3DTSS_TEXTURETRANSFORMFLAGS:
		st.textransform = value;
		return S_OK;
	case D3DTSS_TEXCOORDINDEX:
		st.texcoordindex = value;
		return S_OK;
	default:
		return unknown_fail("D3DTSS", static_cast<unsigned long>(type));
	}
}

HRESULT rs2_ffp_get_texture_stage_state(DWORD stage, D3DTEXTURESTAGESTATETYPE type,
                                        DWORD *value) {
	if (!value || stage > 1)
		return unknown_fail("stage", static_cast<unsigned long>(stage));
	const Rs2FfpTexStage &st = g_snap.stage[stage];
	switch (type) {
	case D3DTSS_COLOROP:
		*value = st.colorop;
		return S_OK;
	case D3DTSS_COLORARG1:
		*value = st.colorarg1;
		return S_OK;
	case D3DTSS_COLORARG2:
		*value = st.colorarg2;
		return S_OK;
	case D3DTSS_ALPHAOP:
		*value = st.alphaop;
		return S_OK;
	case D3DTSS_ALPHAARG1:
		*value = st.alphaarg1;
		return S_OK;
	case D3DTSS_ALPHAARG2:
		*value = st.alphaarg2;
		return S_OK;
	case D3DTSS_MAGFILTER:
		*value = st.magfilter;
		return S_OK;
	case D3DTSS_MINFILTER:
		*value = st.minfilter;
		return S_OK;
	case D3DTSS_MIPFILTER:
		*value = st.mipfilter;
		return S_OK;
	case D3DTSS_ADDRESSU:
		*value = st.addressu;
		return S_OK;
	case D3DTSS_ADDRESSV:
		*value = st.addressv;
		return S_OK;
	case D3DTSS_TEXTURETRANSFORMFLAGS:
		*value = st.textransform;
		return S_OK;
	case D3DTSS_TEXCOORDINDEX:
		*value = st.texcoordindex;
		return S_OK;
	default:
		*value = 0;
		return unknown_fail("D3DTSS", static_cast<unsigned long>(type));
	}
}

HRESULT rs2_ffp_set_transform(D3DTRANSFORMSTATETYPE type, const void *matrix) {
	if (!matrix) return unknown_fail("D3DTS", static_cast<unsigned long>(type));
	// Pointer to the array, not to its first float, so the copy length is the
	// destination slot's own size and a slot that is not float[16] stops the
	// build here. The source length is pinned in port/ffp_state_test.cpp.
	float (*slot)[16] = nullptr;
	switch (type) {
	case D3DTS_WORLD:
		slot = &g_snap.world;
		break;
	case D3DTS_VIEW:
		slot = &g_snap.view;
		break;
	case D3DTS_PROJECTION:
		slot = &g_snap.proj;
		break;
	case D3DTS_TEXTURE0:
		slot = &g_snap.tex0;
		break;
	case D3DTS_TEXTURE1:
		slot = &g_snap.tex1;
		break;
	default:
		return unknown_fail("D3DTS", static_cast<unsigned long>(type));
	}
	std::memcpy(slot, matrix, sizeof(*slot));
	return S_OK;
}

HRESULT rs2_ffp_set_viewport(const D3DVIEWPORT8 *viewport) {
	if (!viewport) return unknown_fail("viewport", 0);
	g_snap.viewport = *viewport;
	return S_OK;
}

HRESULT rs2_ffp_set_material(const void *material) {
	if (!material) return unknown_fail("material", 0);
	std::memcpy(&g_snap.material, material, sizeof(g_snap.material));
	return S_OK;
}

HRESULT rs2_ffp_set_light(DWORD index, const D3DLIGHT8 *light) {
	if (index != 0 || !light || light->Type != D3DLIGHT_DIRECTIONAL)
		return D3DERR_INVALIDCALL;
	const auto &d = light->Direction;
	const float len = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
	if (!(len > 0) || !std::isfinite(len)) return D3DERR_INVALIDCALL;
	auto &sun = g_snap.light;
	sun.to_light[0] = -d.x / len;
	sun.to_light[1] = -d.y / len;
	sun.to_light[2] = -d.z / len;
	const auto rgb = [](float *out, const D3DCOLORVALUE &c) {
		out[0] = c.r;
		out[1] = c.g;
		out[2] = c.b;
	};
	rgb(sun.diffuse, light->Diffuse);
	rgb(sun.specular, light->Specular);
	rgb(sun.ambient, light->Ambient);
	return S_OK;
}

HRESULT rs2_ffp_light_enable(DWORD index, BOOL enabled) {
	if (index != 0) return D3DERR_INVALIDCALL;
	g_snap.light.enabled = enabled != FALSE;
	return S_OK;
}

Rs2FfpFog rs2_ffp_linear_fog(const Rs2FfpRs &rs) {
	const bool table = rs.fogtablemode == D3DFOG_LINEAR;
	if (!rs.fogenable || (!table && rs.fogvertexmode != D3DFOG_LINEAR)) return {};
	const auto distance = [](DWORD value) {
		const std::uint32_t bits = static_cast<std::uint32_t>(value);
		float f;
		std::memcpy(&f, &bits, sizeof(f));
		return f;
	};
	const float start = distance(rs.fogstart), end = distance(rs.fogend);
	if (!(end > start) || !std::isfinite(start) || !std::isfinite(end)) return {};
	return {start, end, table};
}

std::uint64_t rs2_ffp_shader_key(DWORD fvf) {
	const unsigned idx = fvf_index(fvf);
	if (idx == 0xF) return 0;

	const Rs2FfpRs &rs = g_snap.rs;
	const Rs2FfpTexStage &s0 = g_snap.stage[0];
	const Rs2FfpTexStage &s1 = g_snap.stage[1];

	// alpharef stays a snapshot uniform (live value is 0). Packing it as 8
	// bits overflowed uint64_t and made the TCI put a <<64 UB.
	constexpr unsigned kKeyBits =
	    4 + 1 + 1 + 1 + 2 + 2 + 1 + 1 + 4 + 1 + 4 + 1 + 4 + 4 + 1 + 1 + 1 +
	    4 + 4 + 2 + 2 + 4 + 2 + 2 + 2 + 1;
	static_assert(kKeyBits <= 64, "shader key overflow");

	std::uint64_t k = 0;
	unsigned bit = 0;
	const auto put = [&](std::uint64_t v, unsigned n) {
		if (n == 0 || bit >= 64 || n > 64u - bit) return;
		k |= (v & ((1ull << n) - 1ull)) << bit;
		bit += n;
	};

	put(idx, 4);
	put(rs.lighting ? 1u : 0u, 1);
	put(rs.specular ? 1u : 0u, 1);
	put(rs.normalize ? 1u : 0u, 1);
	put(rs.shademode, 2);
	put(rs.cullmode, 2);
	put(rs.zenable ? 1u : 0u, 1);
	put(rs.zwrite ? 1u : 0u, 1);
	put(rs.zfunc, 4);
	put(rs.alphatest ? 1u : 0u, 1);
	put(rs.alphafunc, 4);
	put(rs.alphablend ? 1u : 0u, 1);
	put(rs.srcblend, 4);
	put(rs.destblend, 4);
	put(rs.diffuse_src, 1);
	put(rs.ambient_src, 1);
	put(rs.fogenable ? 1u : 0u, 1);
	put(s0.colorop, 4);
	put(s0.alphaop, 4);
	put(s0.textransform, 2);
	put(s0.magfilter, 2);
	put(s1.colorop, 4);
	put(s1.colorarg1, 2);
	put(s1.colorarg2, 2);
	put(s1.textransform, 2);
	put((s1.texcoordindex & D3DTSS_TCI_CAMERASPACENORMAL) ? 1u : 0u, 1);
	(void)bit;
	return k;
}
