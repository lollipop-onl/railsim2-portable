// Mesh bridge for the portable text X-file loader.
#pragma once

#include <d3dx8.h>

struct Rs2XMesh;

HRESULT rs2_d3d8_create_mesh(IDirect3DDevice8 *device, const Rs2XMesh &source,
                             ID3DXMesh **out);
