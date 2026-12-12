// SDL window + GL 3.3 core context. SDL/GL entry points are runtime-only.

#include "ffp_window.h"
#include <algorithm>
#include <cmath>

#ifndef RS2_HAVE_SDL2
#define RS2_HAVE_SDL2 0
#endif
#ifndef RS2_HAVE_OPENGL
#define RS2_HAVE_OPENGL 0
#endif

#if RS2_HAVE_SDL2 && RS2_HAVE_OPENGL
#include "ffp_gl.h"
#include <SDL.h>
#if defined(__APPLE__)
#define GL_SILENCE_DEPRECATION 1
#include <OpenGL/gl3.h>
#else
#define GL_GLEXT_PROTOTYPES 1
#include <GL/glcorearb.h>
#endif
#endif

struct Rs2FfpTarget {
	int width, height;
#if RS2_HAVE_SDL2 && RS2_HAVE_OPENGL
	GLuint target = 0, color = 0, depth = 0;
#endif
};

struct Rs2FfpWindow : Rs2FfpTarget {
#if RS2_HAVE_SDL2 && RS2_HAVE_OPENGL
	SDL_Window *window = nullptr;
	SDL_GLContext context = nullptr;
#endif
};

namespace {
Rs2FfpWindowHandle g_current = nullptr;
Rs2FfpTarget *g_offscreen = nullptr;

#if RS2_HAVE_SDL2 && RS2_HAVE_OPENGL
int g_sdl_video_refs = 0;

bool make_target(Rs2FfpTarget &win) {
	glGenFramebuffers(1, &win.target);
	glBindFramebuffer(GL_FRAMEBUFFER, win.target);
	glGenRenderbuffers(1, &win.color);
	glBindRenderbuffer(GL_RENDERBUFFER, win.color);
	glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, win.width, win.height);
	glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, win.color);
	glGenRenderbuffers(1, &win.depth);
	glBindRenderbuffer(GL_RENDERBUFFER, win.depth);
	glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, win.width, win.height);
	glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, win.depth);
	glBindRenderbuffer(GL_RENDERBUFFER, 0);
	return glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
}

void delete_target(Rs2FfpTarget &target) {
	glDeleteFramebuffers(1, &target.target);
	glDeleteRenderbuffers(1, &target.depth);
	glDeleteRenderbuffers(1, &target.color);
}

void teardown_video() {
	if (g_sdl_video_refs > 0) {
		--g_sdl_video_refs;
	}
	if (g_sdl_video_refs == 0) {
		SDL_QuitSubSystem(SDL_INIT_VIDEO);
	}
}
#endif
}  // namespace

Rs2WindowFit rs2_window_fit(int width, int height, int win_w, int win_h) {
	if (width <= 0 || height <= 0 || win_w <= 0 || win_h <= 0) return {};
	const double scale = std::min(double(win_w) / width, double(win_h) / height);
	const int w = std::max(1, int(std::lround(width * scale)));
	const int h = std::max(1, int(std::lround(height * scale)));
	return {width, height, (win_w - w) / 2, (win_h - h) / 2, w, h};
}

bool Rs2WindowFit::to_game(int &px, int &py) const {
	if (!w || !h) return false;
	px = int(std::floor((px - x) * double(width) / w));
	py = int(std::floor((py - y) * double(height) / h));
	return px >= 0 && py >= 0 && px < width && py < height;
}

void Rs2WindowFit::to_window(int &px, int &py) const {
	if (!w || !h) return;
	px = x + int((px + 0.5) * w / width);
	py = y + int((py + 0.5) * h / height);
}

Rs2WindowFit rs2_window_client() {
#if RS2_HAVE_SDL2 && RS2_HAVE_OPENGL
	if (g_current) {
		int w, h;
		SDL_GetWindowSize(g_current->window, &w, &h);
		return rs2_window_fit(g_current->width, g_current->height, w, h);
	}
#endif
	return {};
}

bool rs2_window_target_size(int &width, int &height) {
	const auto *target = g_offscreen ? g_offscreen : g_current;
	if (!target) return false;
	width = target->width;
	height = target->height;
	return true;
}

bool rs2_window_offscreen(int width, int height, const std::function<bool()> &draw) {
#if RS2_HAVE_SDL2 && RS2_HAVE_OPENGL
	if (!g_current || g_offscreen || width <= 0 || height <= 0 || !draw) return false;
	struct TemporaryTarget : Rs2FfpTarget {
		~TemporaryTarget() {
			glBindFramebuffer(GL_FRAMEBUFFER, g_current->target);
			delete_target(*this);
			g_offscreen = nullptr;
		}
	} tile{{width, height}};
	if (!make_target(tile)) return false;
	g_offscreen = &tile;
	return draw();
#else
	(void)width;
	(void)height;
	(void)draw;
	return false;
#endif
}

bool rs2_ffp_window_create(int width, int height, const char *title,
                           Rs2FfpWindowHandle *out_window, bool fullscreen) {
	if (out_window) *out_window = nullptr;
	if (width <= 0 || height <= 0 || !out_window) return false;

#if !RS2_HAVE_SDL2 || !RS2_HAVE_OPENGL
	(void)title;
	(void)fullscreen;
	return false;
#else
	if (g_sdl_video_refs == 0) {
		if (SDL_InitSubSystem(SDL_INIT_VIDEO) != 0) return false;
	}
	++g_sdl_video_refs;

	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
#if defined(__APPLE__)
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
#endif
	SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
	// D3DFMT_D24S8, the first format lib/graphic.cpp FindDepthStencilFormat asks for.
	SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
	SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);

	const char *name = title ? title : "RailSim2";
	SDL_Window *win = SDL_CreateWindow(name, SDL_WINDOWPOS_UNDEFINED,
	                                   SDL_WINDOWPOS_UNDEFINED, width, height,
	                                   SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE);
	if (!win) {
		teardown_video();
		return false;
	}

	if (fullscreen && SDL_SetWindowFullscreen(win, SDL_WINDOW_FULLSCREEN_DESKTOP) != 0)
		SDL_Log("Fullscreen unavailable, continuing in a window: %s", SDL_GetError());
	SDL_GLContext ctx = SDL_GL_CreateContext(win);
	if (!ctx) {
		SDL_DestroyWindow(win);
		teardown_video();
		return false;
	}
	if (SDL_GL_MakeCurrent(win, ctx) != 0) {
		SDL_GL_DeleteContext(ctx);
		SDL_DestroyWindow(win);
		teardown_video();
		return false;
	}

	auto *handle = new Rs2FfpWindow;
	handle->window = win;
	handle->context = ctx;
	handle->width = width;
	handle->height = height;
	if (!make_target(*handle)) {
		rs2_ffp_window_destroy(handle);
		return false;
	}
	g_current = handle;
	*out_window = handle;
	return true;
#endif
}

Rs2FfpWindowHandle rs2_ffp_window_current() { return g_current; }

void *rs2_ffp_window_sdl_native() {
#if RS2_HAVE_SDL2 && RS2_HAVE_OPENGL
	if (!g_current) return nullptr;
	return g_current->window;
#else
	return nullptr;
#endif
}

void rs2_ffp_window_try_present() {
	if (g_current) (void)rs2_ffp_window_present(g_current);
}

bool rs2_ffp_window_present(Rs2FfpWindowHandle window) {
#if !RS2_HAVE_SDL2 || !RS2_HAVE_OPENGL
	(void)window;
	return false;
#else
	if (!window || !window->window || !window->context) return false;
	if (SDL_GL_MakeCurrent(window->window, window->context) != 0) return false;
	int dw, dh;
	SDL_GL_GetDrawableSize(window->window, &dw, &dh);
	const auto fit = rs2_window_fit(window->width, window->height, dw, dh);
	if (!fit.w || !fit.h) return true;  // minimized
	glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
	if (fit.w != dw || fit.h != dh) {
		const GLfloat black[] = {0, 0, 0, 1};
		glClearBufferfv(GL_COLOR, 0, black);
	}
	const int top = dh - fit.y;
	glBlitFramebuffer(0, 0, window->width, window->height,
	                  fit.x, top - fit.h, fit.x + fit.w, top, GL_COLOR_BUFFER_BIT, GL_LINEAR);
	SDL_GL_SwapWindow(window->window);
	glBindFramebuffer(GL_FRAMEBUFFER, window->target);
	return true;
#endif
}

bool rs2_ffp_window_destroy(Rs2FfpWindowHandle window) {
#if !RS2_HAVE_SDL2 || !RS2_HAVE_OPENGL
	(void)window;
	return false;
#else
	if (!window) return false;
	SDL_GL_MakeCurrent(window->window, window->context);
	if (g_current == window) {
		rs2_ffp_gl_reset();
		g_current = nullptr;
	}
	if (window->context) {
		delete_target(*window);
		SDL_GL_DeleteContext(window->context);
		window->context = nullptr;
	}
	if (window->window) {
		SDL_DestroyWindow(window->window);
		window->window = nullptr;
	}
	delete window;
	teardown_video();
	return true;
#endif
}
