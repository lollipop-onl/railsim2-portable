#pragma once

#include <d3d8.h>

// CStringTexture's atlas contains fixed-height rows shared by all skins.
void rs2_font_measure(const char *cp932, int &width, int &height);
bool rs2_font_draw(IDirect3DTexture8 *texture, int x, int y, const char *cp932,
                   D3DCOLOR color, D3DCOLOR shadow, int width, int height);

// One coverage byte per pixel. The shadow extends one pixel past the mask.
bool rs2_font_blit(IDirect3DTexture8 *texture, int x, int y, const BYTE *mask,
                   int width, int height, D3DCOLOR color, D3DCOLOR shadow);
