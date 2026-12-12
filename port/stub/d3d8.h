#pragma once

#include "windows.h"

#ifndef D3DCOLOR_DEFINED
#define D3DCOLOR_DEFINED
// Not DWORD: DWORD stays 8 bytes on LP64 because game code keeps pointers in
// it (#155), but a colour must stay 4 bytes to match the FVF diffuse slot.
typedef std::uint32_t D3DCOLOR;
#endif

typedef DWORD D3DFORMAT;
typedef DWORD D3DRENDERSTATETYPE;
typedef DWORD D3DTEXTURESTAGESTATETYPE;
typedef DWORD D3DTRANSFORMSTATETYPE;
typedef DWORD D3DPRIMITIVETYPE;
typedef DWORD D3DCULL;
typedef DWORD D3DCMPFUNC;
typedef DWORD D3DBLEND;
typedef DWORD D3DTEXTUREOP;
typedef DWORD D3DTEXTUREARG;
typedef DWORD D3DTEXTUREADDRESS;
typedef DWORD D3DTEXTURETRANSFORMFLAGS;

#define D3DFMT_UNKNOWN 0
#define D3DFMT_R8G8B8 20
#define D3DFMT_A8R8G8B8 21
#define D3DFMT_X8R8G8B8 22
#define D3DFMT_R5G6B5 23
#define D3DFMT_X1R5G5B5 24
#define D3DFMT_A1R5G5B5 25
#define D3DFMT_A4R4G4B4 26
#define D3DFMT_R3G3B2 27
#define D3DFMT_A8 28
#define D3DFMT_A8R3G3B2 29
#define D3DFMT_X4R4G4B4 30
#define D3DFMT_D16_LOCKABLE 70
#define D3DFMT_D32 71
#define D3DFMT_D15S1 73
#define D3DFMT_D24S8 75
#define D3DFMT_D24X8 77
#define D3DFMT_D24X4S4 79
#define D3DFMT_D16 80

#define D3DCLEAR_TARGET 0x00000001L
#define D3DCLEAR_ZBUFFER 0x00000002L

#define D3DPOOL_DEFAULT 0
#define D3DPOOL_MANAGED 1
#define D3DPOOL_SYSTEMMEM 2

#define D3DPT_POINTLIST 1
#define D3DPT_LINELIST 2
#define D3DPT_LINESTRIP 3
#define D3DPT_TRIANGLELIST 4
#define D3DPT_TRIANGLESTRIP 5
#define D3DPT_TRIANGLEFAN 6

#define D3DFVF_XYZ 0x002
#define D3DFVF_XYZRHW 0x004
#define D3DFVF_NORMAL 0x010
#define D3DFVF_DIFFUSE 0x040
#define D3DFVF_TEX1 0x100
#define D3DFVF_TEX2 0x200
#define D3DFVF_POSITION_MASK 0x00E
#define D3DFVF_XYZB1 0x006
#define D3DFVF_XYZB2 0x008
#define D3DFVF_XYZB3 0x00A
#define D3DFVF_XYZB4 0x00C
#define D3DFVF_XYZB5 0x00E
#define D3DFVF_PSIZE 0x020
#define D3DFVF_SPECULAR 0x080
#define D3DFVF_TEXCOUNT_MASK 0xF00
#define D3DFVF_TEXCOUNT_SHIFT 8
#define D3DFVF_TEXTUREFORMAT2 0
#define D3DFVF_TEXTUREFORMAT1 3
#define D3DFVF_TEXTUREFORMAT3 1
#define D3DFVF_TEXTUREFORMAT4 2
#define D3DFVF_TEXCOORDSIZE1(i) (D3DFVF_TEXTUREFORMAT1 << ((i)*2 + 16))
#define D3DFVF_TEXCOORDSIZE2(i) (D3DFVF_TEXTUREFORMAT2)
#define D3DFVF_TEXCOORDSIZE3(i) (D3DFVF_TEXTUREFORMAT3 << ((i)*2 + 16))
#define D3DFVF_TEXCOORDSIZE4(i) (D3DFVF_TEXTUREFORMAT4 << ((i)*2 + 16))

#define D3DCULL_NONE 1
#define D3DCULL_CW 2
#define D3DCULL_CCW 3

// D3D8 enumerants (unique so the FFP shadow can switch on type).
#define D3DRS_ZENABLE 7
#define D3DRS_SHADEMODE 9
#define D3DRS_ZWRITEENABLE 14
#define D3DRS_SRCBLEND 19
#define D3DRS_DESTBLEND 20
#define D3DRS_NORMALIZENORMALS 21
#define D3DRS_CULLMODE 22
#define D3DRS_SPECULARENABLE 29
#define D3DRS_ALPHABLENDENABLE 27
#define D3DRS_FOGENABLE 28
#define D3DRS_FOGCOLOR 34
#define D3DRS_FOGTABLEMODE 35
#define D3DRS_FOGSTART 36
#define D3DRS_FOGEND 37
#define D3DRS_LIGHTING 137
#define D3DRS_AMBIENT 139
#define D3DRS_FOGVERTEXMODE 140
#define D3DRS_FOGDENSITY 38
#define D3DRS_STENCILENABLE 52
#define D3DRS_STENCILFAIL 53
#define D3DRS_STENCILZFAIL 54
#define D3DRS_STENCILPASS 55
#define D3DRS_STENCILFUNC 56
#define D3DRS_STENCILREF 57
#define D3DRS_STENCILMASK 58
#define D3DRS_STENCILWRITEMASK 59
#define D3DRS_TEXTUREFACTOR 60
#define D3DRS_COLORVERTEX 141

#define D3DTS_WORLD 0
#define D3DTS_VIEW 1
#define D3DTS_PROJECTION 2

#define D3DSHADE_FLAT 1
#define D3DSHADE_GOURAUD 2

#define D3DTSS_COLOROP 1
#define D3DTSS_COLORARG1 2
#define D3DTSS_COLORARG2 3
#define D3DTSS_ALPHAOP 4
#define D3DTSS_ALPHAARG1 5
#define D3DTSS_ALPHAARG2 6
#define D3DTSS_MAGFILTER 16
#define D3DTSS_MINFILTER 17
#define D3DTSS_MIPFILTER 18
#define D3DTSS_ADDRESSU 13
#define D3DTSS_ADDRESSV 14
#define D3DTSS_TEXTURETRANSFORMFLAGS 24

#define D3DTOP_DISABLE 1
#define D3DTOP_SELECTARG1 2
#define D3DTOP_MODULATE 4
#define D3DTOP_ADDSMOOTH 11

#define D3DTA_TEXTURE 2
#define D3DTA_CURRENT 1
#define D3DTA_DIFFUSE 0

#define D3DTADDRESS_WRAP 1
#define D3DTADDRESS_MIRROR 2
#define D3DTADDRESS_CLAMP 3
#define D3DTADDRESS_BORDER 4
#define D3DTADDRESS_MIRRORONCE 5

#define D3DTTFF_DISABLE 0
#define D3DTTFF_COUNT2 2
#define D3DTS_TEXTURE0 16
#define D3DTS_TEXTURE1 17

#define D3DTSS_TEXCOORDINDEX 11
#define D3DTSS_TCI_PASSTHRU 0x00000000
#define D3DTSS_TCI_CAMERASPACENORMAL 0x00010000
#define D3DTEXF_NONE 0
#define D3DTEXF_POINT 1
#define D3DTEXF_LINEAR 2

#define D3DCMP_NEVER 1
#define D3DCMP_LESS 2
#define D3DCMP_EQUAL 3
#define D3DCMP_LESSEQUAL 4
#define D3DCMP_GREATER 5
#define D3DCMP_NOTEQUAL 6
#define D3DCMP_GREATEREQUAL 7
#define D3DCMP_ALWAYS 8

#define D3DBLEND_ZERO 1
#define D3DBLEND_ONE 2
#define D3DBLEND_SRCCOLOR 3
#define D3DBLEND_INVSRCCOLOR 4
#define D3DBLEND_SRCALPHA 5
#define D3DBLEND_INVSRCALPHA 6
#define D3DBLEND_DESTALPHA 7
#define D3DBLEND_INVDESTALPHA 8
#define D3DBLEND_DESTCOLOR 9
#define D3DBLEND_INVDESTCOLOR 10

#define D3DRS_ALPHATESTENABLE 15
#define D3DRS_ZFUNC 23
#define D3DRS_DIFFUSEMATERIALSOURCE 145
#define D3DRS_AMBIENTMATERIALSOURCE 147
#define D3DMCS_MATERIAL 0
#define D3DMCS_COLOR1 1
#define D3DLOCK_READONLY 0x00000010L
#define D3DLOCK_NOSYSLOCK 0x00000800L
#define D3DSTENCILOP_KEEP 1
#define D3DSTENCILOP_REPLACE 3
#define D3DSTENCILOP_INCR 7
#define D3DSTENCILOP_DECR 8
#define D3DCLEAR_STENCIL 0x00000004L
#define D3DRS_ALPHAFUNC 16
#define D3DRS_ALPHAREF 17

#define D3DFOG_NONE 0
#define D3DFOG_EXP 1
#define D3DFOG_EXP2 2
#define D3DFOG_LINEAR 3

#define D3DTOP_MODULATE 4
#define D3DTOP_DISABLE 1
#define D3DTA_TEXTURE 2
#define D3DTA_CURRENT 1

#define D3DUSAGE_RENDERTARGET 0x00000001L
#define D3DUSAGE_DEPTHSTENCIL 0x00000002L

#define D3DCS_LEFT 0x00000001L
#define D3DCS_RIGHT 0x00000002L
#define D3DCS_TOP 0x00000004L
#define D3DCS_BOTTOM 0x00000008L
#define D3DCS_FRONT 0x00000010L
#define D3DCS_BACK 0x00000020L
#define D3DCS_PLANE0 0x00000040L
#define D3DCS_PLANE1 0x00000080L
#define D3DCS_PLANE2 0x00000100L
#define D3DCS_PLANE3 0x00000200L
#define D3DCS_PLANE4 0x00000400L
#define D3DCS_PLANE5 0x00000800L
#define D3DCS_ALL (D3DCS_LEFT|D3DCS_RIGHT|D3DCS_TOP|D3DCS_BOTTOM|D3DCS_FRONT|D3DCS_BACK| \
                   D3DCS_PLANE0|D3DCS_PLANE1|D3DCS_PLANE2|D3DCS_PLANE3|D3DCS_PLANE4|D3DCS_PLANE5)

#define D3DPRASTERCAPS_FOGVERTEX 0x00000080L
#define D3DPRASTERCAPS_FOGTABLE 0x00000100L
#define D3DPRASTERCAPS_FOGRANGE 0x00010000L
#define D3DPTEXTURECAPS_ALPHA 0x00000004L
#define D3DPTEXTURECAPS_MIPMAP 0x00004000L
#define D3DTEXOPCAPS_BUMPENVMAP 0x00200000L

#define D3DMULTISAMPLE_NONE 0
#define D3DSWAPEFFECT_DISCARD 1
#define D3DADAPTER_DEFAULT 0

#define D3DERR_DEVICELOST ((HRESULT)0x88760868L)
#define D3DERR_DEVICENOTRESET ((HRESULT)0x88760869L)
#define D3DERR_NOTAVAILABLE ((HRESULT)0x8876086AL)
#define D3DERR_INVALIDCALL ((HRESULT)0x8876086CL)

enum D3DRESOURCETYPE { D3DRTYPE_SURFACE = 1, D3DRTYPE_TEXTURE = 3 };

// The structs below hold the members tracked sources read, in upstream SDK
// order -- d3d8types.h, except d3d8caps.h for D3DCAPS8 and d3d8.h for
// D3DADAPTER_IDENTIFIER8 -- so later additions land at their real position.
// Compiling cannot tell that the order is wrong: nothing takes offsetof of one
// of these, nothing initializes one with a positional aggregate initializer,
// and the one sizeof reaching any of them, the ZeroMemory in
// SetPresentParam (lib/graphic.cpp), spans a whole struct. That is a property
// of these structs, not of the stubs at large: D3DMATERIAL8 over in d3dx8.h is
// copied by layout, so reordering it would go just as unnoticed and break the
// FFP material. A member out of place here stays invisible until a backend
// starts filling one of these in. D3DLOCKED_RECT, D3DCLIPSTATUS8 and
// D3DVIEWPORT8 are whole because upstream has no further members, not because
// the rule stops at them.
struct D3DPRESENT_PARAMETERS {
  UINT BackBufferWidth;
  UINT BackBufferHeight;
  D3DFORMAT BackBufferFormat;
  UINT BackBufferCount;
  UINT MultiSampleType;
  UINT SwapEffect;
  HWND hDeviceWindow;
  BOOL Windowed;
  BOOL EnableAutoDepthStencil;
  D3DFORMAT AutoDepthStencilFormat;
  UINT FullScreen_RefreshRateInHz;
  UINT FullScreen_PresentationInterval;
};

struct D3DLOCKED_RECT {
  INT Pitch;
  void* pBits;
};

struct D3DSURFACE_DESC {
  D3DFORMAT Format;
  D3DRESOURCETYPE Type;
  DWORD Usage;
  UINT MultiSampleType;
  UINT Width;
  UINT Height;
};

struct D3DINDEXBUFFER_DESC {
  UINT Size;
};

struct D3DADAPTER_IDENTIFIER8 {
  char Description[512];
};

struct D3DDISPLAYMODE {
  UINT Width;
  UINT Height;
  D3DFORMAT Format;
};

struct D3DCAPS8 {
  DWORD RasterCaps;
  DWORD TextureCaps;
  DWORD MaxTextureWidth;
  DWORD MaxTextureHeight;
  DWORD TextureOpCaps;
  DWORD MaxSimultaneousTextures;
  DWORD MaxActiveLights;
  DWORD MaxPrimitiveCount;
};

struct D3DCLIPSTATUS8 {
  DWORD ClipUnion;
  DWORD ClipIntersection;
};

struct D3DVIEWPORT8 {
  DWORD X;
  DWORD Y;
  DWORD Width;
  DWORD Height;
  float MinZ;
  float MaxZ;
};

struct IDirect3D8;
struct IDirect3DDevice8;
struct IDirect3DTexture8;
struct IDirect3DBaseTexture8;
typedef IDirect3DBaseTexture8* LPDIRECT3DBASETEXTURE8;
struct IDirect3DSurface8;
struct IDirect3DVertexBuffer8;
struct IDirect3DIndexBuffer8;
struct IDirect3DSwapChain8;

typedef IDirect3D8* LPDIRECT3D8;
typedef IDirect3DDevice8* LPDIRECT3DDEVICE8;
typedef IDirect3DTexture8* LPDIRECT3DTEXTURE8;
typedef IDirect3DSurface8* LPDIRECT3DSURFACE8;
typedef IDirect3DVertexBuffer8* LPDIRECT3DVERTEXBUFFER8;
typedef IDirect3DIndexBuffer8* LPDIRECT3DINDEXBUFFER8;

// M3 core FFP shadow (#80). Bodies in port/ffp_state.cpp.
HRESULT rs2_ffp_set_render_state(D3DRENDERSTATETYPE type, DWORD value);
HRESULT rs2_ffp_get_render_state(D3DRENDERSTATETYPE type, DWORD* value);
HRESULT rs2_ffp_set_texture_stage_state(DWORD stage, D3DTEXTURESTAGESTATETYPE type,
                                        DWORD value);
HRESULT rs2_ffp_set_transform(D3DTRANSFORMSTATETYPE type, const void* matrix);
HRESULT rs2_ffp_set_viewport(const D3DVIEWPORT8* viewport);
HRESULT rs2_ffp_set_material(const void* material);
struct D3DLIGHT8;
HRESULT rs2_ffp_set_light(DWORD index, const D3DLIGHT8* light);
HRESULT rs2_ffp_light_enable(DWORD index, BOOL enabled);

// CPU UP ring + program intern (#74 / #92). Bodies in port/ffp_fvf.cpp.
HRESULT rs2_ffp_draw_primitive_up(DWORD prim_type, UINT prim_count, const void *data,
                                  UINT stride);
HRESULT rs2_ffp_set_fvf(DWORD fvf);

// Device wire (#120). GL/SDL failures are ignored; HRESULT stays the CPU result.
void rs2_ffp_gl_try_after_up();
void rs2_ffp_gl_try_clear(DWORD flags, D3DCOLOR color, float z, DWORD stencil);
void rs2_ffp_window_try_present();

// Called before swapping the back buffer on every Present on a device CreateDevice returned, with the
// number of Presents that device has made (#214). Port-only; null clears it.
typedef void (*Rs2PresentHook)(UINT presents);
void rs2_d3d8_set_present_hook(Rs2PresentHook hook);

// Bodies in port/d3d8_device.cpp (#214).
HRESULT rs2_d3d8_create_device(D3DPRESENT_PARAMETERS* params, IDirect3DDevice8** dev);
void rs2_d3d8_fill_caps(D3DCAPS8* caps);

// The CPU buffer in ffp_fvf.cpp owns the bytes, including while bound to stream 0.
struct IDirect3DVertexBuffer8 : IUnknown {
  virtual HRESULT Lock(UINT offset, UINT size, BYTE** data, DWORD flags) = 0;
  virtual HRESULT Unlock() = 0;
  virtual UINT rs2_stride() const = 0;
  virtual HRESULT rs2_record(D3DPRIMITIVETYPE type, UINT start, UINT count) = 0;
};

struct IDirect3DBaseTexture8 : IUnknown {};
struct IDirect3DTexture8 : IDirect3DBaseTexture8 {
  virtual UINT GetLevelCount() = 0;
  virtual HRESULT GetLevelDesc(UINT, D3DSURFACE_DESC*) = 0;
  HRESULT GetSurfaceLevel(UINT, IDirect3DSurface8**) { return E_NOTIMPL; }
  virtual HRESULT LockRect(UINT, D3DLOCKED_RECT*, const RECT*, DWORD) = 0;
  virtual HRESULT UnlockRect(UINT) = 0;
  virtual UINT rs2_width() const = 0;
  virtual UINT rs2_height() const = 0;
  virtual unsigned rs2_version() const = 0;
  virtual const unsigned char* rs2_rgba() = 0;
};

struct IDirect3DDevice8 : IUnknown {
  struct TextureStage {
    IDirect3DTexture8* texture = nullptr;
    ~TextureStage() { if (texture) texture->Release(); }
  } rs2_stages[2];
  struct VertexStream {
    IDirect3DVertexBuffer8* buffer = nullptr;
    VertexStream() = default;
    VertexStream(const VertexStream&) = delete;
    VertexStream& operator=(const VertexStream&) = delete;
    ~VertexStream() { if (buffer) buffer->Release(); }
  } rs2_stream;
  UINT rs2_clears = 0;
  UINT rs2_presents = 0;
  Rs2PresentHook rs2_present_hook = nullptr;
  D3DVIEWPORT8 rs2_viewport = {};

  HRESULT SetRenderState(D3DRENDERSTATETYPE type, DWORD value) {
    return rs2_ffp_set_render_state(type, value);
  }
  HRESULT GetRenderState(D3DRENDERSTATETYPE type, DWORD* state) {
    return rs2_ffp_get_render_state(type, state);
  }
  HRESULT SetTextureStageState(DWORD stage, D3DTEXTURESTAGESTATETYPE type, DWORD value) {
    return rs2_ffp_set_texture_stage_state(stage, type, value);
  }
  HRESULT SetTransform(D3DTRANSFORMSTATETYPE type, const void* matrix) {
    return rs2_ffp_set_transform(type, matrix);
  }
  HRESULT SetMaterial(const void* material) { return rs2_ffp_set_material(material); }
  HRESULT SetLight(DWORD index, const D3DLIGHT8* light) {
    return rs2_ffp_set_light(index, light);
  }
  HRESULT LightEnable(DWORD index, BOOL enabled) {
    return rs2_ffp_light_enable(index, enabled);
  }
  HRESULT Clear(DWORD, const void *, DWORD flags, D3DCOLOR color, float z, DWORD stencil) {
    ++rs2_clears;
    rs2_ffp_gl_try_clear(flags, color, z, stencil);
    return S_OK;
  }
  HRESULT SetTexture(DWORD, IDirect3DTexture8*);
  HRESULT GetTexture(DWORD, IDirect3DBaseTexture8**);
  HRESULT DrawPrimitive(D3DPRIMITIVETYPE type, UINT start, UINT count) {
    if (!rs2_stream.buffer) return D3DERR_INVALIDCALL;
    const HRESULT hr = rs2_stream.buffer->rs2_record(type, start, count);
    if (hr == S_OK) rs2_ffp_gl_try_after_up();
    return hr;
  }
  // CPU record, then try apply_uniforms + gl_draw. GL false is ignored.
  HRESULT DrawPrimitiveUP(D3DPRIMITIVETYPE type, UINT count, const void *data,
                          UINT stride) {
    const HRESULT hr = rs2_ffp_draw_primitive_up(type, count, data, stride);
    if (hr == S_OK) {
      SetStreamSource(0, nullptr, 0);
      rs2_ffp_gl_try_after_up();
    }
    return hr;
  }
  HRESULT DrawIndexedPrimitive(D3DPRIMITIVETYPE, UINT, UINT, UINT, UINT, const void*) { return S_OK; }
  HRESULT SetStreamSource(UINT stream, IDirect3DVertexBuffer8* vb, UINT stride) {
    if (stream != 0 || (vb && stride != vb->rs2_stride())) return D3DERR_INVALIDCALL;
    if (vb) vb->AddRef();
    if (rs2_stream.buffer) rs2_stream.buffer->Release();
    rs2_stream.buffer = vb;
    return S_OK;
  }
  HRESULT SetVertexShader(DWORD fvf) { return rs2_ffp_set_fvf(fvf); }
  HRESULT BeginScene() { return S_OK; }
  HRESULT EndScene() { return S_OK; }
  // Swap last rs2_ffp_window_create handle if any. Never auto-creates a window.
  HRESULT Present(const RECT *, const RECT *, HWND, void *) {
    ++rs2_presents;
    if (rs2_present_hook) rs2_present_hook(rs2_presents);
    rs2_ffp_window_try_present();
    return S_OK;
  }
  HRESULT GetViewport(D3DVIEWPORT8* viewport) {
    if (!viewport) return D3DERR_INVALIDCALL;
    *viewport = rs2_viewport;
    return S_OK;
  }
  HRESULT SetViewport(const D3DVIEWPORT8* viewport) {
    const HRESULT hr = rs2_ffp_set_viewport(viewport);
    if (hr == S_OK) rs2_viewport = *viewport;
    return hr;
  }
  HRESULT CreateTexture(UINT, UINT, UINT, DWORD, D3DFORMAT, DWORD, IDirect3DTexture8**);
  HRESULT CopyRects(IDirect3DSurface8*, const RECT*, UINT, IDirect3DSurface8*, const POINT*) { return S_OK; }
  HRESULT GetDeviceCaps(D3DCAPS8* caps) {
    if (!caps) return D3DERR_INVALIDCALL;
    rs2_d3d8_fill_caps(caps);
    return S_OK;
  }
  HRESULT Reset(D3DPRESENT_PARAMETERS*) { return S_OK; }
  HRESULT SetRenderTarget(IDirect3DSurface8*, IDirect3DSurface8*) { return S_OK; }
  HRESULT GetRenderTarget(IDirect3DSurface8**) { return S_OK; }
  HRESULT GetDepthStencilSurface(IDirect3DSurface8**) { return S_OK; }
  HRESULT CreateVertexBuffer(UINT length, DWORD usage, DWORD fvf, DWORD pool,
                             IDirect3DVertexBuffer8** out);
  HRESULT CreateImageSurface(UINT, UINT, D3DFORMAT, IDirect3DSurface8**) { return S_OK; }
  HRESULT CreateDepthStencilSurface(UINT, UINT, D3DFORMAT, DWORD, IDirect3DSurface8**) { return S_OK; }
  HRESULT TestCooperativeLevel() { return S_OK; }
  HRESULT SetClipStatus(const void*) { return S_OK; }
  DWORD GetAvailableTextureMem() { return 64u * 1024u * 1024u; }
};

struct IDirect3DSurface8 : IUnknown {
  HRESULT GetDesc(D3DSURFACE_DESC*) { return S_OK; }
  HRESULT LockRect(void*, void*, DWORD) { return S_OK; }
  HRESULT UnlockRect() { return S_OK; }
};

struct IDirect3DIndexBuffer8 : IUnknown {
  virtual HRESULT Lock(UINT, UINT, BYTE**, DWORD) = 0;
  virtual HRESULT Unlock() = 0;
  virtual HRESULT GetDesc(D3DINDEXBUFFER_DESC*) = 0;
};

struct IDirect3D8 : IUnknown {
  HRESULT CreateDevice(UINT, DWORD, HWND, DWORD, D3DPRESENT_PARAMETERS* params,
                       IDirect3DDevice8** dev) {
    return rs2_d3d8_create_device(params, dev);
  }
  HRESULT GetAdapterCount() { return 1; }
  HRESULT GetAdapterIdentifier(UINT, DWORD, D3DADAPTER_IDENTIFIER8* id) {
    std::memset(id, 0, sizeof(*id));
    return S_OK;
  }
  HRESULT GetAdapterDisplayMode(UINT, D3DDISPLAYMODE* mode) {
    std::memset(mode, 0, sizeof(*mode));
    return S_OK;
  }
  UINT GetAdapterModeCount(UINT) { return 0; }
  HRESULT EnumAdapterModes(UINT, UINT, D3DDISPLAYMODE*) { return S_OK; }
  HRESULT CheckDeviceFormat(UINT, DWORD, D3DFORMAT, DWORD, D3DRESOURCETYPE, D3DFORMAT) { return S_OK; }
  HRESULT CheckDepthStencilMatch(UINT, DWORD, D3DFORMAT, D3DFORMAT, D3DFORMAT) { return S_OK; }
};

#define D3D_SDK_VERSION 220
#define D3DDEVTYPE_HAL 1
#define D3DDEVTYPE_REF 2
#define D3DCREATE_HARDWARE_VERTEXPROCESSING 0x00000040L
#define D3DCREATE_SOFTWARE_VERTEXPROCESSING 0x00000020L

inline IDirect3D8* Direct3DCreate8(UINT) {
  static IDirect3D8 inst;
  return &inst;
}
