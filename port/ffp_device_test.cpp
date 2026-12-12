// Device wire self-test (#120). No SDL window: GL/Present failures are
// ignored and HRESULT stays S_OK for CPU record / no-op Present / Clear.

#include "ffp_fvf.h"
#include "ffp_gl.h"
#include "ffp_state.h"
#include "ffp_window.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {

using Color = std::uint32_t;

struct VtxTL {
	float x, y, z, rhw;
	Color d;
};

bool expect(bool ok, const char *label) {
	if (!ok) std::fprintf(stderr, "self-test: %s\n", label);
	return ok;
}

bool set_vertex_shader_ok() {
	rs2_ffp_up_reset();
	IDirect3DDevice8 dev;
	if (!expect(dev.SetVertexShader(0) != S_OK && !rs2_ffp_current_fvf(),
	            "reject missing FVF"))
		return false;
	const float shadow[][3] = {{0, 1, 0}, {1, -1, 0}, {-1, -1, 0}};
	if (!expect(dev.SetVertexShader(RS2_FVF_S) == S_OK &&
	                dev.DrawPrimitiveUP(D3DPT_TRIANGLELIST, 1, shadow, sizeof(shadow[0])) == S_OK,
	            "draw XYZ shadow volume"))
		return false;
	const auto *volume = rs2_ffp_up_last();
	if (!expect(volume && volume->fvf == RS2_FVF_S && volume->bytes == sizeof(shadow) &&
	                !std::memcmp(volume->vertices, shadow, sizeof(shadow)),
	            "shadow volume stores positions only"))
		return false;
	if (!expect(dev.SetVertexShader(RS2_FVF_TL) == S_OK, "set FVF_TL"))
		return false;
	if (!expect(rs2_ffp_current_fvf() == RS2_FVF_TL, "current FVF_TL"))
		return false;
	return true;
}

bool draw_up_records_without_gl() {
	rs2_ffp_state_reset();
	rs2_ffp_up_reset();
	VtxTL verts[3] = {{0, 0, 0, 1, 0xFFFFFFFFu},
	                  {10, 0, 0, 1, 0xFF00FF00u},
	                  {5, 8, 0, 1, 0xFFFF0000u}};

	IDirect3DDevice8 dev;
	if (!expect(dev.SetVertexShader(RS2_FVF_TL) == S_OK, "fvf")) return false;
	if (!expect(dev.DrawPrimitiveUP(D3DPT_TRIANGLELIST, 1, verts, sizeof(VtxTL)) ==
	                S_OK,
	            "UP HRESULT"))
		return false;

	const Rs2FfpUpRecord *rec = rs2_ffp_up_last();
	if (!expect(rec != nullptr && rec->prim_type == D3DPT_TRIANGLELIST &&
	                rec->prim_count == 1 && rec->vertices != nullptr &&
	                rec->program != nullptr,
	            "CPU record"))
		return false;
	if (!expect(!rs2_ffp_gl_draw(rec), "GL draw still fails")) return false;
	return true;
}

bool stream_draws_from_bound_vertices() {
	rs2_ffp_state_reset();
	rs2_ffp_up_reset();
	IDirect3DDevice8 dev;
	const VtxTL verts[] = {{0, 0, 0, 1, 0xFFFFFFFFu}, {2, 3, 0, 1, 0xFF00FF00u},
	                       {4, 5, 0, 1, 0xFFFF0000u}};
	const UINT stride = sizeof(VtxTL);
	IDirect3DVertexBuffer8 *vb = nullptr;
	if (!expect(FAILED(dev.CreateVertexBuffer(0, 0, RS2_FVF_TL, D3DPOOL_MANAGED, &vb)) &&
	                FAILED(dev.CreateVertexBuffer(sizeof(verts), 0, 0,
	                                              D3DPOOL_MANAGED, &vb)) && !vb,
	            "reject empty or unsupported vertex buffers"))
		return false;
	if (!expect(dev.CreateVertexBuffer(sizeof(verts), 0, RS2_FVF_TL,
	                                   D3DPOOL_MANAGED, &vb) == S_OK && vb,
	            "create managed vertex buffer"))
		return false;
	if (!expect(dev.SetStreamSource(0, vb, stride) == S_OK && vb->Release() == 1,
	            "stream owns a reference after the caller releases its own"))
		return false;
	if (!expect(dev.SetStreamSource(0, vb, stride) == S_OK &&
	                FAILED(dev.SetStreamSource(1, vb, stride)) &&
	                FAILED(dev.SetStreamSource(0, vb, stride - 1)),
	            "rebind stream zero and reject other streams or mismatched strides"))
		return false;

	BYTE *data = nullptr;
	if (!expect(vb->Lock(0, 0, &data, 0) == S_OK && data, "whole-buffer lock"))
		return false;
	std::memcpy(data, verts, sizeof(verts));
	if (!expect(FAILED(vb->Lock(0, stride, &data, 0)) && !data &&
	                dev.SetVertexShader(RS2_FVF_TL) == S_OK &&
	                FAILED(dev.DrawPrimitive(D3DPT_LINELIST, 1, 1)),
	            "a locked buffer rejects another lock and drawing"))
		return false;
	if (!expect(vb->Unlock() == S_OK && FAILED(vb->Unlock()) &&
	                vb->Lock(stride, 2 * stride, &data, D3DLOCK_READONLY) == S_OK &&
	                data && std::memcmp(data, verts + 1, 2 * stride) == 0 &&
	                vb->Unlock() == S_OK,
	            "offset lock reads the tail exactly once"))
		return false;

	if (!expect(FAILED(dev.DrawPrimitive(D3DPT_LINELIST, 2, 1)) &&
	                FAILED(dev.DrawPrimitive(D3DPT_LINELIST, 0x40000000u, 1)) &&
	                FAILED(dev.DrawPrimitive(D3DPT_TRIANGLEFAN, 0, ~0u)) &&
	                dev.SetVertexShader(RS2_FVF_L) == S_OK &&
	                FAILED(dev.DrawPrimitive(D3DPT_LINELIST, 1, 1)) &&
	                rs2_ffp_up_count() == 0,
	            "out-of-bounds, wrapped and incompatible draws leave no record"))
		return false;
	if (!expect(dev.SetVertexShader(RS2_FVF_TL) == S_OK &&
	                dev.DrawPrimitive(D3DPT_LINELIST, 1, 1) == S_OK &&
	                dev.DrawPrimitive(D3DPT_POINTLIST, 0, 1) == S_OK,
	            "start is a vertex index and stream binding survives a draw"))
		return false;
	if (!expect(dev.DrawPrimitiveUP(D3DPT_POINTLIST, 1, verts, stride) == S_OK &&
	                FAILED(dev.DrawPrimitive(D3DPT_POINTLIST, 0, 1)),
	            "UP clears stream zero"))
		return false;
	const Rs2FfpUpRecord *line = rs2_ffp_up_at(0);
	return expect(rs2_ffp_up_count() == 3 && line && line->program &&
	                  line->fvf == RS2_FVF_TL && line->prim_type == D3DPT_LINELIST &&
	                  line->prim_count == 1 && line->stride == stride &&
	                  line->bytes == 2 * stride && line->vertices &&
	                  std::memcmp(line->vertices, verts + 1, line->bytes) == 0,
	              "stream draw owns the requested vertices after releasing the buffer");
}

bool present_clear_no_window() {
	if (!expect(rs2_ffp_window_current() == nullptr, "no current window"))
		return false;

	IDirect3DDevice8 dev;
	if (!expect(dev.Present(nullptr, nullptr, nullptr, nullptr) == S_OK,
	            "Present no window"))
		return false;
	if (!expect(rs2_ffp_window_current() == nullptr, "Present did not create"))
		return false;

	if (!expect(dev.Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, 0, 1.0f,
	                      0) == S_OK,
	            "Clear no context"))
		return false;
	if (!expect(rs2_ffp_window_current() == nullptr, "Clear did not create"))
		return false;

	Rs2FfpWindowHandle w = reinterpret_cast<Rs2FfpWindowHandle>(0x1);
	if (!expect(!rs2_ffp_window_create(640, 480, "check", &w) && w == nullptr,
	            "create still fails"))
		return false;
	return true;
}

int self_test() {
	if (!set_vertex_shader_ok()) return 1;
	if (!draw_up_records_without_gl()) return 1;
	if (!stream_draws_from_bound_vertices()) return 1;
	if (!present_clear_no_window()) return 1;
	return 0;
}

}  // namespace

int main(int argc, char **argv) {
	if (argc == 2 && std::strcmp(argv[1], "--self-test") == 0) return self_test();
	std::fprintf(stderr, "usage: %s --self-test\n", argv[0]);
	return 2;
}
