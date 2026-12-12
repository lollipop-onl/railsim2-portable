// Link interned FFP VS/FS, draw UP records, apply uniforms. GL entry
// points are runtime-only.

#include "ffp_gl.h"
#include "ffp_window.h"

#include "ffp_state.h"

#include <cstdint>
#include <cstdio>

#ifndef RS2_HAVE_OPENGL
#define RS2_HAVE_OPENGL 0
#endif
#ifndef RS2_HAVE_SDL2
#define RS2_HAVE_SDL2 0
#endif

#if RS2_HAVE_SDL2 && RS2_HAVE_OPENGL
#include <SDL.h>
#endif

#if RS2_HAVE_OPENGL
#if defined(__APPLE__)
#define GL_SILENCE_DEPRECATION 1
#include <OpenGL/gl3.h>
#else
#define GL_GLEXT_PROTOTYPES 1
#include <GL/glcorearb.h>
#endif
#include <unordered_map>
#endif

namespace {

bool known_prim(DWORD prim_type) {
	switch (prim_type) {
	case D3DPT_POINTLIST:
	case D3DPT_LINELIST:
	case D3DPT_LINESTRIP:
	case D3DPT_TRIANGLELIST:
	case D3DPT_TRIANGLESTRIP:
	case D3DPT_TRIANGLEFAN:
		return true;
	default:
		return false;
	}
}

bool record_ready(const Rs2FfpUpRecord *record, Rs2FfpLayout *layout) {
	if (!record || !record->vertices || !record->program) return false;
	if (record->stride == 0 || record->bytes == 0) return false;
	if (record->bytes % record->stride != 0) return false;
	if (!known_prim(record->prim_type)) return false;
	if (!rs2_ffp_layout(record->fvf, layout)) return false;
	if (layout->stride != record->stride) return false;
	return true;
}

#if RS2_HAVE_OPENGL
GLenum gl_prim(DWORD prim_type) {
	switch (prim_type) {
	case D3DPT_POINTLIST:
		return GL_POINTS;
	case D3DPT_LINELIST:
		return GL_LINES;
	case D3DPT_LINESTRIP:
		return GL_LINE_STRIP;
	case D3DPT_TRIANGLELIST:
		return GL_TRIANGLES;
	case D3DPT_TRIANGLESTRIP:
		return GL_TRIANGLE_STRIP;
	case D3DPT_TRIANGLEFAN:
		return GL_TRIANGLE_FAN;
	default:
		return 0;
	}
}

void bind_attr(GLuint loc, bool present, UINT off, GLint size, GLenum type,
               GLboolean norm, GLsizei stride) {
	if (!present) {
		glDisableVertexAttribArray(loc);
		return;
	}
	glEnableVertexAttribArray(loc);
	glVertexAttribPointer(loc, size, type, norm, stride,
	                      reinterpret_cast<const void *>(static_cast<std::uintptr_t>(off)));
}

void bind_layout(const Rs2FfpLayout &layout) {
	const GLsizei stride = static_cast<GLsizei>(layout.stride);
	bind_attr(0, (layout.attrs & RS2_FFP_ATTR_POSITION) != 0, layout.off_position, 3,
	          GL_FLOAT, GL_FALSE, stride);
	bind_attr(1, (layout.attrs & RS2_FFP_ATTR_RHW) != 0, layout.off_rhw, 1, GL_FLOAT,
	          GL_FALSE, stride);
	bind_attr(2, (layout.attrs & RS2_FFP_ATTR_NORMAL) != 0, layout.off_normal, 3,
	          GL_FLOAT, GL_FALSE, stride);
	// D3DCOLOR is 0xAARRGGBB; LE memory is B,G,R,A. GL_BGRA as size is the
	// core-profile unpack into shader vec4 (R,G,B,A). Not a client array:
	// the pointer is a VBO offset (ARRAY_BUFFER is bound).
	if (layout.attrs & RS2_FFP_ATTR_DIFFUSE) {
		glEnableVertexAttribArray(3);
		glVertexAttribPointer(3, GL_BGRA, GL_UNSIGNED_BYTE, GL_TRUE, stride,
		                      reinterpret_cast<const void *>(
		                          static_cast<std::uintptr_t>(layout.off_diffuse)));
	} else {
		glDisableVertexAttribArray(3);
	}
	bind_attr(4, (layout.attrs & RS2_FFP_ATTR_TEX0) != 0, layout.off_tex0, 2, GL_FLOAT,
	          GL_FALSE, stride);
	bind_attr(5, (layout.attrs & RS2_FFP_ATTR_TEX1) != 0, layout.off_tex1, 2, GL_FLOAT,
	          GL_FALSE, stride);
}

struct VboSlot {
	GLuint vao = 0;
	GLuint vbo = 0;
};

constexpr unsigned kVboRing = 16;

bool ensure_slot(VboSlot *slot) {
	if (slot->vao != 0 && slot->vbo != 0) return true;
	if (slot->vao == 0) glGenVertexArrays(1, &slot->vao);
	if (slot->vbo == 0) glGenBuffers(1, &slot->vbo);
	return slot->vao != 0 && slot->vbo != 0;
}

void d3dcolor_rgba(DWORD c, float out[4]) {
	out[0] = static_cast<float>((c >> 16) & 0xffu) / 255.0f;
	out[1] = static_cast<float>((c >> 8) & 0xffu) / 255.0f;
	out[2] = static_cast<float>(c & 0xffu) / 255.0f;
	out[3] = static_cast<float>((c >> 24) & 0xffu) / 255.0f;
}

void set_mat4(GLuint prog, const char *name, const float *m) {
	const GLint loc = glGetUniformLocation(prog, name);
	if (loc < 0) return;
	// D3D row-major last-row translation becomes a GL last-column
	// translation when the 16 floats are read as column-major.
	glUniformMatrix4fv(loc, 1, GL_FALSE, m);
}

void set_vec4(GLuint prog, const char *name, const float *v) {
	const GLint loc = glGetUniformLocation(prog, name);
	if (loc >= 0) glUniform4fv(loc, 1, v);
}

void set_vec3(GLuint prog, const char *name, float x, float y, float z) {
	const GLint loc = glGetUniformLocation(prog, name);
	if (loc >= 0) glUniform3f(loc, x, y, z);
}

void set_float(GLuint prog, const char *name, float v) {
	const GLint loc = glGetUniformLocation(prog, name);
	if (loc >= 0) glUniform1f(loc, v);
}

void set_int(GLuint prog, const char *name, int v) {
	const GLint loc = glGetUniformLocation(prog, name);
	if (loc >= 0) glUniform1i(loc, v);
}

struct CachedTexture {
	GLuint name = 0;
	unsigned version = 0;
};

struct Stage {
	IDirect3DTexture8 *texture = nullptr;
	GLuint direct = 0;
	GLuint sampler = 0;
};

struct GlObjects {
	std::unordered_map<Rs2FfpProgramHandle, unsigned> linked;
	VboSlot ring[kVboRing]{};
	unsigned head = 0;
	std::unordered_map<IDirect3DTexture8 *, CachedTexture> textures;
	Stage stages[2]{};
	GLuint white = 0;
};

// ~CApp can release the device after other translation units' static
// destructors. The window's context, not static destruction order, owns this.
GlObjects *g_gl = nullptr;

GlObjects &objects() {
	if (!g_gl) g_gl = new GlObjects;
	return *g_gl;
}

GLuint ensure_white() {
	GLuint &white = objects().white;
	if (white != 0) return white;
	glGenTextures(1, &white);
	if (white == 0) return 0;
	const unsigned char px[4] = {255, 255, 255, 255};
	glBindTexture(GL_TEXTURE_2D, white);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
	return white;
}

bool bind_texture(IDirect3DTexture8 *texture) {
	CachedTexture &cached = objects().textures[texture];
	const bool fresh = cached.name == 0;
	if (fresh) glGenTextures(1, &cached.name);
	if (!cached.name) return false;
	glBindTexture(GL_TEXTURE_2D, cached.name);
	if (!fresh && cached.version == texture->rs2_version()) return true;
	const auto *rgba = texture->rs2_rgba();
	if (!rgba) return false;
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, texture->rs2_width(), texture->rs2_height(),
	             0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
	const UINT levels = texture->GetLevelCount();
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, static_cast<GLint>(levels - 1));
	if (levels > 1) glGenerateMipmap(GL_TEXTURE_2D);
	cached.version = texture->rs2_version();
	return true;
}

GLint wrap_mode(DWORD mode) {
	switch (mode) {
	case D3DTADDRESS_CLAMP: return GL_CLAMP_TO_EDGE;
	case D3DTADDRESS_MIRROR: return GL_MIRRORED_REPEAT;
	case D3DTADDRESS_BORDER: return GL_CLAMP_TO_BORDER;
	default: return GL_REPEAT;
	}
}

bool bind_stage(unsigned stage, const Rs2FfpTexStage &state, GLuint white) {
	Stage &s = objects().stages[stage];
	glActiveTexture(GL_TEXTURE0 + stage);
	if (s.texture) {
		if (!bind_texture(s.texture)) return false;
	} else {
		glBindTexture(GL_TEXTURE_2D, s.direct ? s.direct : white);
	}
	// The same texture can be sampled with different filters at each stage.
	if (!s.sampler) glGenSamplers(1, &s.sampler);
	if (!s.sampler) return false;
	const bool linear = state.minfilter == D3DTEXF_LINEAR;
	GLint min_filter = linear ? GL_LINEAR : GL_NEAREST;
	if (s.texture && s.texture->GetLevelCount() > 1) {
		if (state.mipfilter == D3DTEXF_POINT)
			min_filter = linear ? GL_LINEAR_MIPMAP_NEAREST : GL_NEAREST_MIPMAP_NEAREST;
		if (state.mipfilter == D3DTEXF_LINEAR)
			min_filter = linear ? GL_LINEAR_MIPMAP_LINEAR : GL_NEAREST_MIPMAP_LINEAR;
	}
	glSamplerParameteri(s.sampler, GL_TEXTURE_MIN_FILTER, min_filter);
	glSamplerParameteri(s.sampler, GL_TEXTURE_MAG_FILTER,
	                    state.magfilter == D3DTEXF_LINEAR ? GL_LINEAR : GL_NEAREST);
	glSamplerParameteri(s.sampler, GL_TEXTURE_WRAP_S, wrap_mode(state.addressu));
	glSamplerParameteri(s.sampler, GL_TEXTURE_WRAP_T, wrap_mode(state.addressv));
	glBindSampler(stage, s.sampler);
	return true;
}

GLenum gl_blend_factor(Rs2FfpBlendFactor f) {
	switch (f) {
	case RS2_FFP_BLEND_ZERO:
		return GL_ZERO;
	case RS2_FFP_BLEND_ONE:
		return GL_ONE;
	case RS2_FFP_BLEND_SRC_ALPHA:
		return GL_SRC_ALPHA;
	case RS2_FFP_BLEND_ONE_MINUS_SRC_ALPHA:
		return GL_ONE_MINUS_SRC_ALPHA;
	}
	return GL_ONE;
}

void gl_toggle(GLenum cap, bool on) {
	if (on)
		glEnable(cap);
	else
		glDisable(cap);
}

GLenum gl_stencil_op(Rs2FfpStencilOp op) {
	switch (op) {
	case RS2_FFP_STENCIL_KEEP: return GL_KEEP;
	case RS2_FFP_STENCIL_REPLACE: return GL_REPLACE;
	case RS2_FFP_STENCIL_INCR_WRAP: return GL_INCR_WRAP;
	case RS2_FFP_STENCIL_DECR_WRAP: return GL_DECR_WRAP;
	}
	return GL_KEEP;
}

void apply_raster(const Rs2FfpRaster &r) {
	gl_toggle(GL_DEPTH_TEST, r.depth_test);
	glDepthFunc(r.depth_func == RS2_FFP_DEPTH_ALWAYS ? GL_ALWAYS : GL_LEQUAL);
	glDepthMask(r.depth_write ? GL_TRUE : GL_FALSE);

	gl_toggle(GL_STENCIL_TEST, r.stencil_test);
	if (r.stencil_test) {
		glStencilMask(r.stencil_write_mask);
		glStencilFunc(r.stencil_func == RS2_FFP_DEPTH_ALWAYS ? GL_ALWAYS : GL_LEQUAL,
		              static_cast<GLint>(r.stencil_ref), r.stencil_mask);
		glStencilOp(gl_stencil_op(r.stencil_fail), gl_stencil_op(r.stencil_zfail),
		            gl_stencil_op(r.stencil_pass));
	}

	gl_toggle(GL_BLEND, r.blend);
	glBlendFunc(gl_blend_factor(r.blend_src), gl_blend_factor(r.blend_dst));

	gl_toggle(GL_CULL_FACE, r.cull);
	glCullFace(r.cull_face == RS2_FFP_FACE_FRONT ? GL_FRONT : GL_BACK);
	glFrontFace(r.front_face == RS2_FFP_WINDING_CCW ? GL_CCW : GL_CW);

	glViewport(r.gl_x, r.gl_y, static_cast<GLsizei>(r.width),
	           static_cast<GLsizei>(r.height));
	glDepthRange(static_cast<double>(r.depth_near), static_cast<double>(r.depth_far));
}

bool current_target_size(unsigned *w, unsigned *h) {
#if RS2_HAVE_SDL2
	int dw, dh;
	if (!rs2_window_target_size(dw, dh)) return false;
	*w = static_cast<unsigned>(dw);
	*h = static_cast<unsigned>(dh);
	return true;
#else
	(void)w;
	(void)h;
	return false;
#endif
}

bool current_raster(Rs2FfpRaster *out) {
	unsigned w = 0;
	unsigned h = 0;
	if (!current_target_size(&w, &h)) return false;
	const Rs2FfpSnapshot *snap = rs2_ffp_state_get();
	return snap && rs2_ffp_raster_state(snap->rs, snap->viewport, w, h, out);
}
#endif

bool has_current_gl_context() {
#if RS2_HAVE_SDL2 && RS2_HAVE_OPENGL
	return SDL_GL_GetCurrentContext() != nullptr;
#else
	return false;
#endif
}

}  // namespace

void rs2_ffp_gl_reset() {
#if RS2_HAVE_OPENGL
	// SDL destroys the objects with the context. Drop every cached name too.
	delete g_gl;
	g_gl = nullptr;
#endif
}

void rs2_ffp_gl_select_texture(unsigned stage, IDirect3DTexture8 *texture) {
#if RS2_HAVE_OPENGL
	if (stage > 1 || !has_current_gl_context()) return;
	Stage &s = objects().stages[stage];
	if (s.direct) glDeleteTextures(1, &s.direct);
	s.direct = 0;
	s.texture = texture;
#else
	(void)stage;
	(void)texture;
#endif
}

void rs2_ffp_gl_forget_texture(IDirect3DTexture8 *texture) {
#if RS2_HAVE_OPENGL
	if (!texture || !g_gl) return;
	for (auto &s : g_gl->stages) {
		if (s.texture == texture) s.texture = nullptr;
	}
	const auto it = g_gl->textures.find(texture);
	if (it == g_gl->textures.end()) return;
	if (has_current_gl_context()) glDeleteTextures(1, &it->second.name);
	g_gl->textures.erase(it);
#else
	(void)texture;
#endif
}

bool rs2_ffp_gl_link(Rs2FfpProgramHandle handle, unsigned *out_program) {
	if (out_program) *out_program = 0;
	if (!handle || !out_program) return false;
	if (!rs2_ffp_program_vs(handle) || !rs2_ffp_program_fs(handle)) return false;

#if !RS2_HAVE_OPENGL
	return false;
#else
	auto &linked = objects().linked;
	const auto found = linked.find(handle);
	if (found != linked.end()) {
		*out_program = found->second;
		return true;
	}

	const char *vs_src = rs2_ffp_program_vs(handle);
	const char *fs_src = rs2_ffp_program_fs(handle);

	const GLuint vs = glCreateShader(GL_VERTEX_SHADER);
	if (vs == 0) return false;
	glShaderSource(vs, 1, &vs_src, nullptr);
	glCompileShader(vs);
	GLint ok = GL_FALSE;
	glGetShaderiv(vs, GL_COMPILE_STATUS, &ok);
	if (!ok) {
		char log[2048]{};
		glGetShaderInfoLog(vs, sizeof(log), nullptr, log);
		std::fprintf(stderr, "ffp_gl: vertex shader: %s\n", log);
		glDeleteShader(vs);
		return false;
	}

	const GLuint fs = glCreateShader(GL_FRAGMENT_SHADER);
	if (fs == 0) {
		glDeleteShader(vs);
		return false;
	}
	glShaderSource(fs, 1, &fs_src, nullptr);
	glCompileShader(fs);
	glGetShaderiv(fs, GL_COMPILE_STATUS, &ok);
	if (!ok) {
		char log[2048]{};
		glGetShaderInfoLog(fs, sizeof(log), nullptr, log);
		std::fprintf(stderr, "ffp_gl: fragment shader: %s\n", log);
		glDeleteShader(vs);
		glDeleteShader(fs);
		return false;
	}

	const GLuint prog = glCreateProgram();
	if (prog == 0) {
		glDeleteShader(vs);
		glDeleteShader(fs);
		return false;
	}
	glAttachShader(prog, vs);
	glAttachShader(prog, fs);
	glLinkProgram(prog);
	glDeleteShader(vs);
	glDeleteShader(fs);
	glGetProgramiv(prog, GL_LINK_STATUS, &ok);
	if (!ok) {
		char log[2048]{};
		glGetProgramInfoLog(prog, sizeof(log), nullptr, log);
		std::fprintf(stderr, "ffp_gl: link: %s\n", log);
		glDeleteProgram(prog);
		return false;
	}

	*out_program = static_cast<unsigned>(prog);
	linked.emplace(handle, *out_program);
	return true;
#endif
}

bool rs2_ffp_gl_draw(const Rs2FfpUpRecord *record) {
	Rs2FfpLayout layout{};
	if (!record_ready(record, &layout)) return false;

#if !RS2_HAVE_OPENGL
	return false;
#else
	unsigned prog = 0;
	if (!rs2_ffp_gl_link(record->program, &prog) || prog == 0) return false;
	const GLenum mode = gl_prim(record->prim_type);
	// GL_POINTS is zero. record_ready already rejected unknown primitives.
	Rs2FfpRaster raster{};
	if (!current_raster(&raster)) return false;

	auto &gl = objects();
	VboSlot &slot = gl.ring[gl.head];
	gl.head = (gl.head + 1u) % kVboRing;
	if (!ensure_slot(&slot)) return false;

	glUseProgram(static_cast<GLuint>(prog));
	glBindVertexArray(slot.vao);
	glBindBuffer(GL_ARRAY_BUFFER, slot.vbo);
	glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(record->bytes),
	             record->vertices, GL_STREAM_DRAW);
	bind_layout(layout);
	apply_raster(raster);
	const GLsizei nvert = static_cast<GLsizei>(record->bytes / record->stride);
	glDrawArrays(mode, 0, nvert);
	glBindBuffer(GL_ARRAY_BUFFER, 0);
	glBindVertexArray(0);
	glUseProgram(0);
	return true;
#endif
}

bool rs2_ffp_gl_apply_uniforms(unsigned program) {
#if !RS2_HAVE_OPENGL
	(void)program;
	return false;
#else
	if (program == 0) return false;
	const Rs2FfpSnapshot *snap = rs2_ffp_state_get();
	if (!snap) return false;

	const GLuint prog = static_cast<GLuint>(program);
	glUseProgram(prog);

	set_mat4(prog, "u_world", snap->world);
	set_mat4(prog, "u_view", snap->view);
	set_mat4(prog, "u_proj", snap->proj);
	set_mat4(prog, "u_tex0_xform", snap->tex0);
	set_mat4(prog, "u_tex1_xform", snap->tex1);

	Rs2FfpRaster raster{};
	if (!current_raster(&raster)) return false;
	const float vp[4] = {
	    static_cast<float>(raster.d3d_x),
	    static_cast<float>(raster.d3d_y),
	    static_cast<float>(raster.width),
	    static_cast<float>(raster.height),
	};
	set_vec4(prog, "u_viewport", vp);

	float ambient[4];
	d3dcolor_rgba(snap->rs.ambient, ambient);
	const auto &light = snap->light;
	if (light.enabled) {
		for (int i = 0; i < 3; ++i) ambient[i] += light.ambient[i];
	}
	set_vec4(prog, "u_ambient", ambient);

	float fog[4];
	d3dcolor_rgba(snap->rs.fogcolor, fog);
	set_vec4(prog, "u_fog_color", fog);
	const auto range = rs2_ffp_linear_fog(snap->rs);
	set_vec3(prog, "u_fog_range", range.start, range.end, range.per_pixel ? 1.0f : 0.0f);

	set_vec4(prog, "u_material_diffuse", snap->material.diffuse);
	set_vec4(prog, "u_material_ambient", snap->material.ambient);
	set_vec4(prog, "u_material_specular", snap->material.specular);
	set_vec4(prog, "u_material_emissive", snap->material.emissive);
	set_float(prog, "u_material_power", snap->material.power);
	set_vec3(prog, "u_light_dir", light.to_light[0], light.to_light[1], light.to_light[2]);
	const float black[3] = {};
	const float *diffuse = light.enabled ? light.diffuse : black;
	const float *specular = light.enabled ? light.specular : black;
	set_vec3(prog, "u_light_color", diffuse[0], diffuse[1], diffuse[2]);
	set_vec3(prog, "u_light_specular", specular[0], specular[1], specular[2]);
	set_float(prog, "u_alpharef", static_cast<float>(snap->rs.alpharef) / 255.0f);

	const GLuint white = ensure_white();
	if (white == 0) return false;
	if (!bind_stage(0, snap->stage[0], white) || !bind_stage(1, snap->stage[1], white))
		return false;
	set_int(prog, "u_tex0", 0);
	set_int(prog, "u_tex1", 1);
	return true;
#endif
}

bool rs2_ffp_gl_tex_bind(unsigned stage, unsigned width, unsigned height,
                         const unsigned char *rgba) {
	if (stage > 1 || width == 0 || height == 0 || !rgba) return false;
#if !RS2_HAVE_OPENGL
	return false;
#else
	Stage &s = objects().stages[stage];
	if (!s.direct) glGenTextures(1, &s.direct);
	if (!s.direct) return false;
	s.texture = nullptr;
	glActiveTexture(GL_TEXTURE0 + stage);
	glBindTexture(GL_TEXTURE_2D, s.direct);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, static_cast<GLsizei>(width),
	             static_cast<GLsizei>(height), 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
	return true;
#endif
}

void rs2_ffp_gl_try_after_up() {
	if (!has_current_gl_context()) return;
	const Rs2FfpUpRecord *rec = rs2_ffp_up_last();
	if (!rec) return;
	unsigned prog = 0;
	if (!rs2_ffp_gl_link(rec->program, &prog) || !rs2_ffp_gl_apply_uniforms(prog)) return;
	(void)rs2_ffp_gl_draw(rec);
}

void rs2_ffp_gl_try_clear(DWORD flags, D3DCOLOR color, float z, DWORD stencil) {
#if !RS2_HAVE_OPENGL
	(void)flags;
	(void)color;
	(void)z;
	(void)stencil;
#else
	if (!has_current_gl_context()) return;
	GLbitfield mask = 0;
	if (flags & D3DCLEAR_TARGET) {
		glClearColor(static_cast<float>((color >> 16) & 0xffu) / 255.0f,
		             static_cast<float>((color >> 8) & 0xffu) / 255.0f,
		             static_cast<float>(color & 0xffu) / 255.0f,
		             static_cast<float>((color >> 24) & 0xffu) / 255.0f);
		mask |= GL_COLOR_BUFFER_BIT;
	}
	if (flags & D3DCLEAR_ZBUFFER) {
		// GL clears obey the previous draw's write mask. D3D8 Clear does not.
		// apply_raster reinstates the device's ZWRITEENABLE on the next draw.
		glDepthMask(GL_TRUE);
		glClearDepth(static_cast<double>(z));
		mask |= GL_DEPTH_BUFFER_BIT;
	}
	if (flags & D3DCLEAR_STENCIL) {
		// Clear every stencil bit even after a masked draw.
		glStencilMask(~0u);
		glClearStencil(static_cast<GLint>(stencil));
		mask |= GL_STENCIL_BUFFER_BIT;
	}
	if (mask == 0) return;
	// GL clears ignore glViewport. A second eye or a second camera must
	// only clear its own region, even before the first draw in that view.
	Rs2FfpRaster r;
	if (!current_raster(&r)) return;
	glEnable(GL_SCISSOR_TEST);
	glScissor(r.gl_x, r.gl_y, static_cast<GLsizei>(r.width), static_cast<GLsizei>(r.height));
	glClear(mask);
	glDisable(GL_SCISSOR_TEST);
#endif
}
