// Portable X-file meshes through the native CMesh and CObject paths.
#define RS2_PATH_NO_FOPEN_WRAP 1
#include "stdafx.h"
#include "CShadowVolume.h"
#include "d3d8_mesh.h"
#include "ffp_fvf.h"
#include "ffp_state.h"
#include "xfile.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>

namespace {

#define REQUIRE(expr) do { if (!(expr)) { \
	std::fprintf(stderr, "mesh test line %d: %s\n", __LINE__, #expr); \
	return false; \
} } while (false)

bool subsets(IDirect3DDevice8 *dev) {
	Rs2XMesh source;
	source.positions = {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}};
	source.faces = {{{0, 1, 2, 3}}, {{0, 3, 2}}};
	source.normals = {{0, 0, 1}, {0, 0, -1}};
	source.normal_faces = {{{0, 0, 0, 0}}, {{1, 1, 1}}};
	source.materials.resize(2);
	source.face_materials = {1, 0};
	source.vertex_colors = {{0, {1.0f, 0.5f, 0.0f, 0.25f}}};
	ID3DXMesh *mesh = nullptr;
	REQUIRE(SUCCEEDED(rs2_d3d8_create_mesh(dev, source, &mesh)));
	REQUIRE(mesh->GetNumVertices() == 7 && mesh->GetNumFaces() == 3);
	REQUIRE(!(mesh->GetOptions() & D3DXMESH_32BIT));
	REQUIRE(mesh->GetFVF() == FVF_NX);

	// CShadowVolume locks all three buffers together.
	BYTE *vb, *ib;
	DWORD *attrs;
	REQUIRE(SUCCEEDED(mesh->LockVertexBuffer(D3DLOCK_READONLY, &vb)));
	REQUIRE(SUCCEEDED(mesh->LockIndexBuffer(D3DLOCK_READONLY, &ib)));
	REQUIRE(SUCCEEDED(mesh->LockAttributeBuffer(D3DLOCK_READONLY, &attrs)));
	const WORD expected[] = {0, 1, 2, 0, 2, 3, 4, 5, 6};
	REQUIRE(std::memcmp(ib, expected, sizeof(expected)) == 0);
	REQUIRE(attrs[0] == 1 && attrs[1] == 1 && attrs[2] == 0);
	REQUIRE(FAILED(mesh->DrawSubset(0)));
	REQUIRE(SUCCEEDED(mesh->UnlockAttributeBuffer()));
	REQUIRE(SUCCEEDED(mesh->UnlockIndexBuffer()));
	REQUIRE(SUCCEEDED(mesh->UnlockVertexBuffer()));

	rs2_ffp_up_reset();
	REQUIRE(SUCCEEDED(mesh->DrawSubset(0)));
	const auto *draw = rs2_ffp_up_last();
	REQUIRE(draw && draw->prim_count == 1 && draw->stride == sizeof(VTX_NX));
	VTX_NX first;
	std::memcpy(&first, draw->vertices, sizeof(first));
	REQUIRE(first.n.z == -1 && first.d == 0x40ff8000 && first.u == 0 && first.v == 0);
	REQUIRE(SUCCEEDED(mesh->DrawSubset(1)));
	draw = rs2_ffp_up_last();
	REQUIRE(draw && draw->prim_count == 2);
	std::memcpy(&first, draw->vertices, sizeof(first));
	REQUIRE(first.n.z == 1 && first.d == 0x40ff8000);
	REQUIRE(SUCCEEDED(mesh->DrawSubset(2)) && rs2_ffp_up_count() == 2);
	REQUIRE(SUCCEEDED(mesh->LockAttributeBuffer(0, &attrs)));
	attrs[0] = 0;
	REQUIRE(SUCCEEDED(mesh->UnlockAttributeBuffer()));
	REQUIRE(SUCCEEDED(mesh->DrawSubset(0)));
	REQUIRE(rs2_ffp_up_last()->prim_count == 2);
	REQUIRE(SUCCEEDED(mesh->DrawSubset(1)));
	REQUIRE(rs2_ffp_up_last()->prim_count == 1);

	// CObject::Pick receives independently owned references.
	IDirect3DVertexBuffer8 *vertices;
	IDirect3DIndexBuffer8 *indices;
	REQUIRE(SUCCEEDED(mesh->GetVertexBuffer(&vertices)));
	REQUIRE(SUCCEEDED(mesh->GetIndexBuffer(&indices)));
	REQUIRE(mesh->Release() == 0);
	D3DINDEXBUFFER_DESC desc{};
	REQUIRE(SUCCEEDED(indices->GetDesc(&desc)) && desc.Size == sizeof(expected));
	REQUIRE(FAILED(indices->Lock(desc.Size - 1, 2, &ib, 0)) && !ib);
	REQUIRE(SUCCEEDED(indices->Lock(0, 0, &ib, D3DLOCK_READONLY)));
	REQUIRE(std::memcmp(ib, expected, sizeof(expected)) == 0);
	REQUIRE(SUCCEEDED(indices->Unlock()) && indices->Release() == 0);
	REQUIRE(SUCCEEDED(vertices->Lock(0, 0, &vb, D3DLOCK_READONLY)));
	REQUIRE(std::memcmp(vb, &first, sizeof(first)) == 0);
	REQUIRE(SUCCEEDED(vertices->Unlock()) && vertices->Release() == 0);

	source.normal_faces[0].indices[2] = -1;
	REQUIRE(FAILED(rs2_d3d8_create_mesh(dev, source, &mesh)) && !mesh);
	source.normals.clear();
	source.normal_faces.clear();
	REQUIRE(SUCCEEDED(rs2_d3d8_create_mesh(dev, source, &mesh)));
	REQUIRE(SUCCEEDED(mesh->DrawSubset(1)));
	std::memcpy(&first, rs2_ffp_up_last()->vertices, sizeof(first));
	REQUIRE(first.n.z == 1);
	mesh->Release();
	source.faces[0].indices[2] = 4;
	REQUIRE(FAILED(rs2_d3d8_create_mesh(dev, source, &mesh)) && !mesh);
	return true;
}

bool wide_indices() {
	// With per-face normals the final triangle needs indices 65535,
	// 65536 and 65537, even though there are only six source positions.
	char path[] = "rs2_mesh_wide_test.x";
	std::FILE *file = std::fopen(path, "wbx");
	REQUIRE(file);
	std::fputs("xof 0302txt 0064\nMesh {6;0;0;0;,1;0;0;,0;1;0;,"
	           "2;0;0;,3;0;0;,2;1;0;;21846;\n", file);
	for (int i = 0; i < 21845; ++i) std::fputs("3;0,1,2;,", file);
	std::fputs("3;3,4,5;;\nMeshMaterialList {2;21846;", file);
	for (int i = 0; i < 21845; ++i) std::fputs("0,", file);
	std::fputs("1;;\n", file);
	for (int i = 0; i < 2; ++i)
		std::fputs("Material {1;1;1;1;;0;0;0;0;;0;0;0;;}\n", file);
	std::fputs("}}\n", file);
	const bool written = std::fclose(file) == 0;
	CMesh mesh;
	const bool loaded = written && mesh.Load(FALSE, path);
	std::remove(path);
	REQUIRE(loaded);
	auto *indexed = mesh.GetObject();
	REQUIRE(indexed->GetNumVertices() == 65538 && (indexed->GetOptions() & D3DXMESH_32BIT));
	REQUIRE(SUCCEEDED(indexed->DrawSubset(1)));
	const auto *draw = rs2_ffp_up_last();
	REQUIRE(draw && draw->prim_count == 1 && draw->bytes == 3 * sizeof(VTX_NX));
	VTX_NX triangle[3];
	std::memcpy(triangle, draw->vertices, sizeof(triangle));
	REQUIRE(triangle[0].x == 2 && triangle[1].x == 3 && triangle[2].y == 1);

	CObject object;
	object.SetMesh(&mesh);
	VEC3 hit;
	REQUIRE(object.Pick(VEC3(2.25f, 0.25f, 1), VEC3(0, 0, -1), &hit, nullptr, 3));
	REQUIRE(hit.x == 2.25f && hit.y == 0.25f && hit.z == 0);

	// Only the last material casts a shadow. The three silhouette edges
	// must all be on that triangle, including the vertices beyond 65535.
	mesh.ResetMatFlag(0);
	mesh.SetMatFlag(0, 1);
	sv3.capsMaxPrim = 65535;
	CShadowVolume shadow;
	shadow.Reset();
	shadow.BuildFromMesh(&object, VEC3(0, 0, -1));
	shadow.Render();
	draw = rs2_ffp_up_last();
	REQUIRE(draw && draw->fvf == FVF_S && draw->prim_count == 3);
	VTX_S edges[9];
	std::memcpy(edges, draw->vertices, sizeof(edges));
	for (int i = 0; i < 9; i += 3) REQUIRE(edges[i].x >= 2 && edges[i + 1].x >= 2);
	return true;
}

bool distribution(IDirect3DDevice8 *dev, const std::filesystem::path &root) {
	unsigned files = 0;
	for (const auto &entry : std::filesystem::recursive_directory_iterator(root)) {
		if (entry.path().extension() != ".x") continue;
		Rs2XMesh source;
		std::string err;
		ID3DXMesh *mesh = nullptr;
		if (!rs2_xfile_parse_file(entry.path().c_str(), &source, &err) ||
		    FAILED(rs2_d3d8_create_mesh(dev, source, &mesh))) {
			std::fprintf(stderr, "failed to load %s: %s\n", entry.path().c_str(), err.c_str());
			return false;
		}
		std::size_t expected = 0, drawn = 0;
		for (const auto &face : source.faces) expected += face.indices.size() - 2;
		REQUIRE(mesh->GetNumFaces() == expected);
		for (std::size_t i = 0; i < source.materials.size(); ++i) {
			rs2_ffp_up_reset();
			REQUIRE(SUCCEEDED(mesh->DrawSubset(i)));
			if (const auto *draw = rs2_ffp_up_last()) drawn += draw->prim_count;
		}
		REQUIRE(drawn == expected);
		mesh->Release();
		++files;
	}
	std::printf("Drew %u Distribution meshes\n", files);
	return files > 0;
}

bool field(const std::filesystem::path &folder) {
	REQUIRE(rs2_chdir(folder.c_str()) == 0);
	CMeshList list;
	CMesh *mesh = list.Get(FALSE, "Field.x");
	REQUIRE(mesh);
	CObject obj;
	obj.SetMesh(mesh);
	REQUIRE(obj.IsMeshValid());
	REQUIRE(mesh->GetObject()->GetNumVertices() == 81);
	REQUIRE(mesh->GetObject()->GetNumFaces() == 128);

	MTX4 identity;
	D3DXMatrixIdentity(&identity);
	devSetState(D3DRS_AMBIENTMATERIALSOURCE, D3DMCS_MATERIAL);
	devSetState(D3DRS_DIFFUSEMATERIALSOURCE, D3DMCS_MATERIAL);
	const auto material_key = rs2_ffp_shader_key(FVF_NX);
	devSetState(D3DRS_AMBIENTMATERIALSOURCE, D3DMCS_COLOR1);
	devSetState(D3DRS_DIFFUSEMATERIALSOURCE, D3DMCS_COLOR1);
	rs2_ffp_up_reset();
	mesh->Render(&identity);
	const auto *draw = rs2_ffp_up_last();
	REQUIRE(draw && draw->program && draw->fvf == FVF_NX);
	REQUIRE(draw->shader_key == material_key);
	REQUIRE(devGetState(D3DRS_AMBIENTMATERIALSOURCE) == D3DMCS_COLOR1);
	REQUIRE(devGetState(D3DRS_DIFFUSEMATERIALSOURCE) == D3DMCS_COLOR1);
	REQUIRE(draw->prim_type == D3DPT_TRIANGLELIST && draw->prim_count == 128);
	REQUIRE(draw->bytes == 128 * 3 * sizeof(VTX_NX));
	VTX_NX quad[6];
	std::memcpy(quad, draw->vertices, sizeof(quad));
	REQUIRE(quad[0].x == -1 && quad[0].y == 0 && quad[0].z == 1 && quad[0].n.y == 1);
	REQUIRE(quad[0].u == -99.75f && quad[0].v == 100.5f);
	REQUIRE(quad[1].x == -0.75f && quad[1].z == 1 && quad[2].z == 0.75f);
	REQUIRE(quad[3].x == -1 && quad[4].x == -0.75f && quad[5].x == -1 && quad[5].z == 0.75f);

	VEC3 hit, tri[3];
	REQUIRE(obj.Pick(VEC3(-0.91f, 1, 0.87f), VEC3(0, -1, 0), &hit, tri, 1));
	REQUIRE(std::abs(hit.x + 0.91f) < 1e-5f && hit.y == 0 && std::abs(hit.z - 0.87f) < 1e-5f);
	REQUIRE(!obj.Pick(VEC3(-2, 1, 2), VEC3(0, -1, 0), &hit, tri, 1));
	return true;
}

bool cache(const std::filesystem::path &folder) {
	REQUIRE(rs2_chdir(folder.c_str()) == 0);
	CMeshList list;
	const D3DCOLOR key = 0xff123456;
	CMesh *original = list.Get(FALSE, "Link.x", key, 1);
	REQUIRE(original && list.Get(FALSE, "Link.x", key, 1) == original);
	CMesh *other_color = list.Get(FALSE, "Link.x", 0xff654321, 1);
	CMesh *other_level = list.Get(FALSE, "Link.x", key, 2);
	REQUIRE(other_color && other_level && original != other_color && original != other_level);
	list.Release(original);
	REQUIRE(!list.Get(FALSE, "does-not-exist.x", key, 1));
	REQUIRE(!list.Get(FALSE, std::string(_MAX_PATH + 1, 'x').c_str(), key, 1));
	REQUIRE(list.Get(FALSE, "Link.x", key, 1) == original);
	REQUIRE(original->GetObject()->GetNumFaces() > 0);
	list.Release(original);
	list.Release(original);
	list.Release(other_level);
	list.Release(other_color);
	return true;
}

bool environment(const std::filesystem::path &game) {
	CMeshList list;
	CMesh *link = list.Get(FALSE, (game / "Skin/Default_Blue/Link.x").c_str());
	REQUIRE(link && link->GetDefaultMaterial(0).Emissive.b == 0.5f);
	CMesh *rod = list.Get(FALSE, (game / "Train/Freitranza01/Rod3.x").c_str());
	REQUIRE(rod && rod->GetDefaultMaterial(0).Specular.r == 1.0f);
	REQUIRE(rod->GetDefaultMaterial(0).Power == 5.0f);

	const auto *s = rs2_ffp_state_get();
	SetDirLight(VEC3(0, -2, 0), MAKE_CV(0.1f, 0.2f, 0.3f, 1));
	REQUIRE(s->light.enabled && s->light.to_light[1] == 1.0f);
	REQUIRE(s->light.diffuse[1] == 0.2f && s->light.specular[2] == 0.3f);
	EnableDirLight(FALSE);
	REQUIRE(!s->light.enabled);
	devSetFog(TRUE, 0xffeeddcc, 0.5f, 120.5f);
	REQUIRE(s->rs.fogstart == 0x3f000000u && s->rs.fogcolor == 0xffeeddcc);
	auto fog = rs2_ffp_linear_fog(s->rs);
	REQUIRE(!fog.per_pixel && fog.start == 0.5f && fog.end == 120.5f);
	devSetPixelFog(TRUE, 0x00112233, 25.0f, 80.0f);
	fog = rs2_ffp_linear_fog(s->rs);
	REQUIRE(fog.per_pixel && fog.start == 25.0f && fog.end == 80.0f);
	devSetPixelFog(FALSE, 0, 0, 0);
	REQUIRE(rs2_ffp_linear_fog(s->rs).end == 0);
	return true;
}

}  // namespace

int main(int argc, char **argv) {
	if (argc != 2) return 2;
	IDirect3DDevice8 device;
	rs2_ffp_state_reset();
	if (!subsets(&device)) return 1;
	const std::filesystem::path root(argv[1]);
	if (!std::filesystem::is_directory(root)) return 77;
	if (!distribution(&device, root)) return 1;
	sv3.pDev = &device;
	const auto game = root / "en/RailSim2";
	const bool ok = wide_indices() && field(game / "Surface/Default") && cache(game / "Skin/Default_Blue") &&
	                environment(game);
	sv3.pDev = nullptr;
	return ok ? 0 : 1;
}
