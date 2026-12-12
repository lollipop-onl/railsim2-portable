// The game reads the same indexed geometry for picking and shadow volumes.
#include "headers.h"
#include "vertex.h"

#include "d3d8_mesh.h"
#include "xfile.h"

#include <algorithm>
#include <cstring>
#include <limits>
#include <map>
#include <memory>

namespace {

struct IndexBuffer final : IDirect3DIndexBuffer8 {
	std::vector<WORD> narrow;
	std::vector<UINT> wide;
	ULONG refs = 1;
	bool locked = false;

	UINT index(std::size_t i) const { return wide.empty() ? narrow[i] : wide[i]; }
	UINT bytes() const {
		return static_cast<UINT>(wide.empty() ? narrow.size() * sizeof(WORD) : wide.size() * sizeof(UINT));
	}

	ULONG AddRef() override { return ++refs; }
	ULONG Release() override {
		const ULONG left = --refs;
		if (!left) delete this;
		return left;
	}
	HRESULT Lock(UINT offset, UINT size, BYTE **out, DWORD) override {
		if (!out) return D3DERR_INVALIDCALL;
		*out = nullptr;
		if (locked || offset >= bytes() || size > bytes() - offset) return D3DERR_INVALIDCALL;
		auto *data = wide.empty() ? reinterpret_cast<BYTE *>(narrow.data())
		                          : reinterpret_cast<BYTE *>(wide.data());
		*out = data + offset;
		locked = true;
		return S_OK;
	}
	HRESULT Unlock() override {
		if (!locked) return D3DERR_INVALIDCALL;
		locked = false;
		return S_OK;
	}
	HRESULT GetDesc(D3DINDEXBUFFER_DESC *out) override {
		if (!out) return D3DERR_INVALIDCALL;
		out->Size = bytes();
		return S_OK;
	}
};

struct Mesh final : ID3DXMesh {
	IDirect3DDevice8 *device;
	IDirect3DVertexBuffer8 *vertices = nullptr;
	IndexBuffer *indices = new IndexBuffer;
	std::vector<DWORD> attributes;
	std::map<DWORD, std::vector<UINT>> subsets;
	std::vector<VTX_NX> triangles;
	DWORD count = 0;
	ULONG refs = 1;
	bool has_colors = false;
	bool attributes_locked = false;

	explicit Mesh(IDirect3DDevice8 *dev) : device(dev) { device->AddRef(); }
	~Mesh() {
		if (vertices) vertices->Release();
		indices->Release();
		device->Release();
	}
	ULONG AddRef() override { return ++refs; }
	ULONG Release() override {
		const ULONG left = --refs;
		if (!left) delete this;
		return left;
	}
	DWORD GetNumFaces() override { return attributes.size(); }
	DWORD GetNumVertices() override { return count; }
	DWORD GetOptions() override { return D3DXMESH_SYSTEMMEM | (indices->wide.empty() ? 0 : D3DXMESH_32BIT); }
	DWORD GetFVF() override { return FVF_NX; }
	HRESULT GetVertexBuffer(IDirect3DVertexBuffer8 **out) override {
		if (!out) return D3DERR_INVALIDCALL;
		vertices->AddRef();
		*out = vertices;
		return S_OK;
	}
	HRESULT GetIndexBuffer(IDirect3DIndexBuffer8 **out) override {
		if (!out) return D3DERR_INVALIDCALL;
		indices->AddRef();
		*out = indices;
		return S_OK;
	}
	HRESULT LockVertexBuffer(DWORD flags, BYTE **out) override {
		return vertices->Lock(0, 0, out, flags);
	}
	HRESULT UnlockVertexBuffer() override { return vertices->Unlock(); }
	HRESULT LockIndexBuffer(DWORD flags, BYTE **out) override {
		return indices->Lock(0, 0, out, flags);
	}
	HRESULT UnlockIndexBuffer() override { return indices->Unlock(); }
	HRESULT LockAttributeBuffer(DWORD flags, DWORD **out) override {
		if (!out) return D3DERR_INVALIDCALL;
		*out = nullptr;
		if (attributes_locked) return D3DERR_INVALIDCALL;
		if (!(flags & D3DLOCK_READONLY)) subsets.clear();
		*out = attributes.data();
		attributes_locked = true;
		return S_OK;
	}
	HRESULT UnlockAttributeBuffer() override {
		if (!attributes_locked) return D3DERR_INVALIDCALL;
		attributes_locked = false;
		return S_OK;
	}
	HRESULT DrawSubset(DWORD material) override {
		if (attributes_locked || indices->locked) return D3DERR_INVALIDCALL;
		// Large stations have dozens of materials. Group triangle offsets
		// once, keeping the original face order for picking and shadows.
		if (subsets.empty()) {
			try {
				for (UINT i = 0; i < attributes.size(); ++i)
					subsets[attributes[i]].push_back(i);
			} catch (const std::bad_alloc &) {
				subsets.clear();
				return E_FAIL;
			}
		}
		const auto subset = subsets.find(material);
		if (subset == subsets.end()) return S_OK;
		BYTE *data;
		HRESULT hr = LockVertexBuffer(D3DLOCK_READONLY, &data);
		if (FAILED(hr)) return hr;

		// Expand after locking so edits through either buffer are visible.
		UINT n = 0;
		for (const auto i : subset->second) {
			for (int k = 0; k < 3; ++k) {
				const UINT index = indices->index(3 * i + k);
				if (index >= count) {
					UnlockVertexBuffer();
					return D3DERR_INVALIDCALL;
				}
				std::memcpy(&triangles[n++], data + sizeof(VTX_NX) * index, sizeof(VTX_NX));
			}
		}
		UnlockVertexBuffer();
		if (!n) return S_OK;
		hr = device->SetVertexShader(FVF_NX);
		if (FAILED(hr)) return hr;
		// D3DMCS_COLOR1 falls back to the material if an X-file has no
		// vertex colors. The packed FVF_NX always has a diffuse channel.
		DWORD diffuse, ambient;
		if (!has_colors) {
			device->GetRenderState(D3DRS_DIFFUSEMATERIALSOURCE, &diffuse);
			device->GetRenderState(D3DRS_AMBIENTMATERIALSOURCE, &ambient);
			device->SetRenderState(D3DRS_DIFFUSEMATERIALSOURCE, D3DMCS_MATERIAL);
			device->SetRenderState(D3DRS_AMBIENTMATERIALSOURCE, D3DMCS_MATERIAL);
		}
		hr = device->DrawPrimitiveUP(D3DPT_TRIANGLELIST, n / 3, triangles.data(), sizeof(VTX_NX));
		if (!has_colors) {
			device->SetRenderState(D3DRS_DIFFUSEMATERIALSOURCE, diffuse);
			device->SetRenderState(D3DRS_AMBIENTMATERIALSOURCE, ambient);
		}
		return hr;
	}
};

VEC3 vec(const Rs2XVec3 &v) { return VEC3(v.x, v.y, v.z); }

unsigned channel(float value) {
	return static_cast<unsigned>(std::min(1.0f, std::max(0.0f, value)) * 255 + 0.5f);
}

bool triangulate(const Rs2XMesh &src, std::vector<VTX_NX> &vertices,
                 std::vector<UINT> &indices, std::vector<DWORD> &attributes) {
	const bool normals = !src.normals.empty();
	if (src.faces.empty() || src.face_materials.size() != src.faces.size() ||
	    src.normal_faces.size() != (normals ? src.faces.size() : 0) ||
	    (!src.uvs.empty() && src.uvs.size() != src.positions.size())) return false;

	std::vector<D3DCOLOR> colors(src.positions.size(), 0xffffffffu);
	for (const auto &entry : src.vertex_colors) {
		if (entry.index < 0 || static_cast<std::size_t>(entry.index) >= colors.size()) return false;
		const auto &c = entry.color;
		colors[entry.index] = D3DCOLOR_ARGB(channel(c.a), channel(c.r), channel(c.g), channel(c.b));
	}

	// X faces can use a different normal at each occurrence of a position.
	std::map<std::pair<std::size_t, std::size_t>, UINT> lookup;
	constexpr auto max_faces = std::numeric_limits<UINT>::max() / (3 * sizeof(VTX_NX));
	for (std::size_t i = 0; i < src.faces.size(); ++i) {
		const auto &face = src.faces[i].indices;
		const int material = src.face_materials[i];
		if (face.size() < 3 || face.size() - 2 > max_faces - attributes.size() ||
		    material < 0 || static_cast<std::size_t>(material) >= src.materials.size() ||
		    (normals && src.normal_faces[i].indices.size() != face.size())) return false;
		for (int p : face)
			if (p < 0 || static_cast<std::size_t>(p) >= src.positions.size()) return false;

		VEC3 normal;
		if (!normals) {
			const VEC3 a = vec(src.positions[face[1]]) - vec(src.positions[face[0]]);
			const VEC3 b = vec(src.positions[face[2]]) - vec(src.positions[face[0]]);
			D3DXVec3Cross(&normal, &a, &b);
			D3DXVec3Normalize(&normal, &normal);
		}
		UINT first = 0, prev = 0;
		for (std::size_t j = 0; j < face.size(); ++j) {
			const std::size_t p = face[j];
			const std::size_t n = normals ? static_cast<std::size_t>(src.normal_faces[i].indices[j]) : i;
			if (normals && n >= src.normals.size()) return false;
			const auto entry = lookup.emplace(std::make_pair(p, n), static_cast<UINT>(vertices.size()));
			if (entry.second) {
				const auto &v = src.positions[p];
				const auto uv = src.uvs.empty() ? Rs2XVec2{} : src.uvs[p];
				vertices.push_back({v.x, v.y, v.z, normals ? vec(src.normals[n]) : normal,
				                    colors[p], uv.u, uv.v});
			}
			const UINT index = entry.first->second;
			if (j == 0) first = index;
			if (j >= 2) {
				indices.insert(indices.end(), {first, prev, index});
				attributes.push_back(material);
			}
			prev = index;
		}
	}
	return true;
}

}  // namespace

HRESULT rs2_d3d8_create_mesh(IDirect3DDevice8 *device, const Rs2XMesh &source,
                             ID3DXMesh **out) {
	if (!out) return D3DERR_INVALIDCALL;
	*out = nullptr;
	if (!device) return D3DERR_INVALIDCALL;
	try {
		auto mesh = std::make_unique<Mesh>(device);
		mesh->has_colors = !source.vertex_colors.empty();
		std::vector<VTX_NX> data;
		std::vector<UINT> indices;
		if (!triangulate(source, data, indices, mesh->attributes)) return D3DERR_INVALIDCALL;
		mesh->count = data.size();
		mesh->triangles.resize(indices.size());
		// Even a file with fewer than 65536 positions can exceed that
		// limit once hard edges split positions by normal.
		if (data.size() <= std::numeric_limits<WORD>::max() + 1u)
			mesh->indices->narrow.assign(indices.begin(), indices.end());
		else
			mesh->indices->wide = std::move(indices);
		const auto size = static_cast<UINT>(data.size() * sizeof(VTX_NX));
		HRESULT hr = device->CreateVertexBuffer(size, 0, FVF_NX, D3DPOOL_SYSTEMMEM, &mesh->vertices);
		if (FAILED(hr)) return hr;
		BYTE *bytes;
		hr = mesh->LockVertexBuffer(0, &bytes);
		if (FAILED(hr)) return hr;
		std::memcpy(bytes, data.data(), size);
		mesh->UnlockVertexBuffer();
		*out = mesh.release();
		return S_OK;
	} catch (const std::bad_alloc &) {
		return E_FAIL;
	}
}
