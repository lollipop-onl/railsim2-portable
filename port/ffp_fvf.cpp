// Closed FVF decode + CPU vertex buffers and shared primitive record ring.

#include "ffp_fvf.h"

#include "ffp_state.h"

#include <limits>
#include <new>
#include <vector>

namespace {

const UINT kUpRing = 16;

struct UpSlot {
	Rs2FfpUpRecord rec{};
	std::vector<unsigned char> bytes;
};

DWORD g_fvf = 0;
UpSlot g_ring[kUpRing];
UINT g_head = 0;
UINT g_count = 0;

bool decode_layout(DWORD fvf, Rs2FfpLayout *out) {
	Rs2FfpLayout layout{};
	layout.fvf = fvf;
	layout.off_rhw = RS2_FFP_ABSENT;
	layout.off_normal = RS2_FFP_ABSENT;
	layout.off_diffuse = RS2_FFP_ABSENT;
	layout.off_tex0 = RS2_FFP_ABSENT;
	layout.off_tex1 = RS2_FFP_ABSENT;

	UINT off = 0;
	const bool has_rhw = (fvf & D3DFVF_XYZRHW) != 0;
	const bool has_xyz = (fvf & D3DFVF_XYZ) != 0;
	if (has_rhw == has_xyz) return false;

	layout.attrs |= RS2_FFP_ATTR_POSITION;
	layout.off_position = 0;
	if (has_rhw) {
		layout.attrs |= RS2_FFP_ATTR_RHW;
		layout.off_rhw = 12;
		off = 16;
	} else {
		off = 12;
	}

	if (fvf & D3DFVF_NORMAL) {
		layout.attrs |= RS2_FFP_ATTR_NORMAL;
		layout.off_normal = off;
		off += 12;
	}
	if (fvf & D3DFVF_DIFFUSE) {
		// D3DCOLOR is 4 bytes even when host DWORD is wider.
		layout.attrs |= RS2_FFP_ATTR_DIFFUSE;
		layout.off_diffuse = off;
		off += 4;
	}

	const unsigned tex = (fvf & 0xF00u) >> 8;
	if (tex >= 1) {
		layout.attrs |= RS2_FFP_ATTR_TEX0;
		layout.off_tex0 = off;
		off += 8;
	}
	if (tex >= 2) {
		layout.attrs |= RS2_FFP_ATTR_TEX1;
		layout.off_tex1 = off;
		off += 8;
	}
	if (tex > 2) return false;

	layout.stride = off;
	*out = layout;
	return true;
}

std::uint64_t vertex_count(DWORD prim_type, std::uint64_t prim_count) {
	if (!prim_count) return 0;
	switch (prim_type) {
	case D3DPT_POINTLIST:
		return prim_count;
	case D3DPT_LINELIST:
		return prim_count * 2;
	case D3DPT_LINESTRIP:
		return prim_count + 1;
	case D3DPT_TRIANGLELIST:
		return prim_count * 3;
	case D3DPT_TRIANGLESTRIP:
	case D3DPT_TRIANGLEFAN:
		return prim_count + 2;
	default:
		return 0;
	}
}

HRESULT record_primitives(DWORD type, UINT count, const void *data, UINT stride,
                          UINT available);

}  // namespace

struct Rs2FfpVertexBuffer final : IDirect3DVertexBuffer8 {
	ULONG refs = 1;
	DWORD fvf;
	std::vector<unsigned char> bytes;
	bool locked = false;

	Rs2FfpVertexBuffer(UINT length, DWORD format) : fvf(format), bytes(length) {}

	ULONG AddRef() override { return ++refs; }
	ULONG Release() override {
		const ULONG left = --refs;
		if (!left) delete this;
		return left;
	}

	HRESULT Lock(UINT offset, UINT size, BYTE **data, DWORD flags) override {
		if (!data) return D3DERR_INVALIDCALL;
		void *p = nullptr;
		const HRESULT hr = rs2_ffp_vb_lock(this, offset, size, &p, flags);
		*data = static_cast<BYTE *>(p);
		return hr;
	}
	HRESULT Unlock() override { return rs2_ffp_vb_unlock(this); }
	UINT rs2_stride() const override { return rs2_ffp_stride(fvf); }
	HRESULT rs2_record(D3DPRIMITIVETYPE type, UINT start, UINT count) override {
		if (locked || fvf != g_fvf) return D3DERR_INVALIDCALL;
		const UINT stride = rs2_stride();
		const std::uint64_t offset = static_cast<std::uint64_t>(start) * stride;
		if (offset >= bytes.size()) return D3DERR_INVALIDCALL;
		return record_primitives(type, count, bytes.data() + offset, stride,
		                         static_cast<UINT>(bytes.size() - offset));
	}
};

HRESULT IDirect3DDevice8::CreateVertexBuffer(UINT length, DWORD, DWORD fvf, DWORD,
                                            IDirect3DVertexBuffer8 **out) {
	if (!out) return D3DERR_INVALIDCALL;
	Rs2FfpVertexBuffer *vb = nullptr;
	const HRESULT hr = rs2_ffp_vb_create(length, fvf, &vb);
	*out = vb;
	return hr;
}

bool rs2_ffp_is_closed(DWORD fvf) {
	switch (fvf) {
	case RS2_FVF_TL:
	case RS2_FVF_TLX:
	case RS2_FVF_L:
	case RS2_FVF_LX:
	case RS2_FVF_LX2:
	case RS2_FVF_N:
	case RS2_FVF_NX:
	case RS2_FVF_NX2:
	case RS2_FVF_S:
		return true;
	default:
		return false;
	}
}

bool rs2_ffp_layout(DWORD fvf, Rs2FfpLayout *out) {
	if (!out || !rs2_ffp_is_closed(fvf)) return false;
	return decode_layout(fvf, out);
}

UINT rs2_ffp_stride(DWORD fvf) {
	Rs2FfpLayout layout;
	if (!rs2_ffp_layout(fvf, &layout)) return 0;
	return layout.stride;
}

HRESULT rs2_ffp_vb_create(UINT length, DWORD fvf, Rs2FfpVertexBuffer **out) {
	if (!out) return D3DERR_INVALIDCALL;
	*out = nullptr;
	if (!length || !rs2_ffp_is_closed(fvf)) return D3DERR_INVALIDCALL;
	try {
		*out = new Rs2FfpVertexBuffer(length, fvf);
	} catch (const std::bad_alloc &) {
		return E_FAIL;
	}
	return S_OK;
}

void rs2_ffp_vb_release(Rs2FfpVertexBuffer *vb) {
	if (vb) vb->Release();
}

HRESULT rs2_ffp_vb_lock(Rs2FfpVertexBuffer *vb, UINT offset, UINT size, void **pp,
                        DWORD) {
	if (!pp) return D3DERR_INVALIDCALL;
	*pp = nullptr;
	if (!vb || vb->locked || offset >= vb->bytes.size() ||
	    size > vb->bytes.size() - offset)
		return D3DERR_INVALIDCALL;
	vb->locked = true;
	*pp = vb->bytes.data() + offset;
	return S_OK;
}

HRESULT rs2_ffp_vb_unlock(Rs2FfpVertexBuffer *vb) {
	if (!vb || !vb->locked) return E_FAIL;
	vb->locked = false;
	return S_OK;
}

DWORD rs2_ffp_vb_fvf(const Rs2FfpVertexBuffer *vb) { return vb ? vb->fvf : 0; }

UINT rs2_ffp_vb_size(const Rs2FfpVertexBuffer *vb) {
	return vb ? static_cast<UINT>(vb->bytes.size()) : 0;
}

HRESULT rs2_ffp_set_fvf(DWORD fvf) {
	if (!rs2_ffp_is_closed(fvf)) return E_FAIL;
	g_fvf = fvf;
	return S_OK;
}

DWORD rs2_ffp_current_fvf() { return g_fvf; }

namespace {

HRESULT record_primitives(DWORD prim_type, UINT prim_count, const void *data,
                          UINT stride, UINT available) {
	Rs2FfpLayout layout;
	if (!data || !rs2_ffp_layout(g_fvf, &layout)) return E_FAIL;
	if (stride != layout.stride) return E_FAIL;
	const std::uint64_t total = vertex_count(prim_type, prim_count) * stride;
	if (!total || total > available) return D3DERR_INVALIDCALL;
	const UINT bytes = static_cast<UINT>(total);
	const std::uint64_t key = rs2_ffp_shader_key(g_fvf);
	Rs2FfpProgramHandle program = nullptr;
	if (!rs2_ffp_program_for_key(key, &program)) return E_FAIL;

	UpSlot &slot = g_ring[g_head];
	const auto *src = static_cast<const unsigned char *>(data);
	slot.bytes.assign(src, src + bytes);
	slot.rec.fvf = g_fvf;
	slot.rec.prim_type = prim_type;
	slot.rec.prim_count = prim_count;
	slot.rec.stride = stride;
	slot.rec.bytes = bytes;
	slot.rec.vertices = slot.bytes.data();
	slot.rec.shader_key = key;
	slot.rec.program = program;

	g_head = (g_head + 1u) % kUpRing;
	if (g_count < kUpRing) ++g_count;
	return S_OK;
}

}  // namespace

HRESULT rs2_ffp_draw_primitive_up(DWORD prim_type, UINT prim_count, const void *data,
                                  UINT stride) {
	return record_primitives(prim_type, prim_count, data, stride,
	                         std::numeric_limits<UINT>::max());
}

void rs2_ffp_up_reset() {
	for (UINT i = 0; i < kUpRing; ++i) {
		g_ring[i] = UpSlot{};
	}
	g_head = 0;
	g_count = 0;
	g_fvf = 0;
}

UINT rs2_ffp_up_count() { return g_count; }

const Rs2FfpUpRecord *rs2_ffp_up_at(UINT index) {
	if (index >= g_count) return nullptr;
	const UINT start = (g_head + kUpRing - g_count) % kUpRing;
	return &g_ring[(start + index) % kUpRing].rec;
}

const Rs2FfpUpRecord *rs2_ffp_up_last() {
	if (g_count == 0) return nullptr;
	return &g_ring[(g_head + kUpRing - 1u) % kUpRing].rec;
}
