#include "rs2_capture.h"

#define RS2_PATH_NO_FOPEN_WRAP 1
#include "path.h"

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <filesystem>
#include <new>

#if RS2_HAVE_OPENGL && RS2_HAVE_SDL2
#include "ffp_window.h"
#include <SDL.h>
#if defined(__APPLE__)
#define GL_SILENCE_DEPRECATION 1
#include <OpenGL/gl3.h>
#else
#define GL_GLEXT_PROTOTYPES 1
#include <GL/glcorearb.h>
#endif
#endif

namespace {

Rs2CaptureReader reader = nullptr;
constexpr int last_number = 99999999;
constexpr unsigned fps = 30;
constexpr unsigned avi_header_size = 224;

bool valid_size(int w, int h) {
	// Both coordinates must fit AVISTREAMHEADER::rcFrame. Keep the
	// uncompressed 30 fps transfer rate representable in the RIFF header.
	return w > 0 && h > 0 && w <= 32767 && h <= 32767 &&
	       static_cast<std::uint64_t>((w * 3 + 3) & ~3) * h * fps <= UINT32_MAX;
}

bool valid_frame(const Rs2CaptureFrame &frame) {
	return valid_size(frame.width, frame.height) &&
	       frame.data.size() == static_cast<std::size_t>(frame.pitch()) * frame.height;
}

bool filename(char *out, const char *base, Rs2CaptureKind kind, int index) {
	if (!base || !*base || index < 0 || index > last_number) return false;
	char name[16];
	std::snprintf(name, sizeof(name), "%08d.%s", index, kind == Rs2CaptureKind::Avi ? "avi" : "bmp");
	return rs2_path_join(out, RS2_PATH_MAX, base,
	                     kind == Rs2CaptureKind::Picture ? "Picture" : "Video", name);
}

std::FILE *create_file(char *path, const char *base, Rs2CaptureKind kind, int &index) {
	while (filename(path, base, kind, index)) {
		// The directory may have changed since the last count. Never
		// truncate a player's existing recording, even after Rewind.
		std::FILE *file = std::fopen(path, "wbx");
		if (file || errno != EEXIST) return file;
		++index;
	}
	return nullptr;
}

// Explicit little-endian fields avoid the host DWORD and struct padding.
struct Writer {
	std::FILE *file;
	bool ok = true;
	void bytes(const void *data, std::size_t size) {
		if (ok && std::fwrite(data, 1, size, file) != size) ok = false;
	}
	void tag(const char *name) { bytes(name, 4); }
	void u16(unsigned n) {
		const unsigned char b[] = {static_cast<unsigned char>(n), static_cast<unsigned char>(n >> 8)};
		bytes(b, 2);
	}
	void u32(unsigned n) { u16(n); u16(n >> 16); }
	void bitmap(int width, int height, unsigned size) {
		u32(40); u32(width); u32(height); u16(1); u16(24);
		u32(0); u32(size); u32(0); u32(0); u32(0); u32(0);
	}
};

std::uint64_t avi_size(unsigned bytes, std::uint64_t count) {
	// Each uncompressed frame has an 8-byte chunk header and a 16-byte idx1 entry.
	return avi_header_size + (8 + bytes) * count + 8 + 16 * count;
}

void avi_header(Writer &out, int width, int height, unsigned bytes, unsigned count) {
	out.tag("RIFF"); out.u32(avi_size(bytes, count) - 8); out.tag("AVI ");
	out.tag("LIST"); out.u32(192); out.tag("hdrl");
	out.tag("avih"); out.u32(56);
	out.u32(1000000 / fps); out.u32(bytes * fps); out.u32(0); out.u32(0x10); // AVIF_HASINDEX
	out.u32(count); out.u32(0); out.u32(1); out.u32(bytes);
	out.u32(width); out.u32(height);
	for (int i = 0; i < 4; ++i) out.u32(0);
	out.tag("LIST"); out.u32(116); out.tag("strl");
	out.tag("strh"); out.u32(56); out.tag("vids"); out.tag("DIB ");
	out.u32(0); out.u32(0); out.u32(0); out.u32(1); out.u32(fps);
	out.u32(0); out.u32(count); out.u32(bytes); out.u32(UINT32_MAX); out.u32(0);
	out.u16(0); out.u16(0); out.u16(width); out.u16(height);
	out.tag("strf"); out.u32(40); out.bitmap(width, height, bytes);
	out.tag("LIST"); out.u32(4 + count * (bytes + 8)); out.tag("movi");
}

void shrink(const Rs2CaptureFrame &src, int scale, Rs2CaptureFrame &dst, int left, int bottom) {
	const int width = std::min(src.width / scale, dst.width - left);
	const int height = std::min(src.height / scale, dst.height - bottom);
	for (int y = 0; y < height; ++y) {
		unsigned char *row = dst.data.data() + (bottom + y) * dst.pitch() + left * 3;
		for (int x = 0; x < width; ++x) {
			unsigned sum[3]{};
			for (int i = 0; i < scale; ++i) {
				const auto *p = src.data.data() + (scale * y + i) * src.pitch() + scale * x * 3;
				for (int j = 0; j < scale; ++j)
					for (int c = 0; c < 3; ++c) sum[c] += *p++;
			}
			for (int c = 0; c < 3; ++c) *row++ = static_cast<unsigned char>(sum[c] / (scale * scale));
		}
	}
}

}  // namespace

bool Rs2CaptureFrame::resize(int w, int h) {
	if (!valid_size(w, h)) return false;
	try {
		// A width change can turn old pixels into row padding.
		const auto size = static_cast<std::size_t>((w * 3 + 3) & ~3) * h;
		if (w != width || h != height || data.size() != size) data.assign(size, 0);
	} catch (const std::bad_alloc &) {
		return false;
	}
	width = w;
	height = h;
	return true;
}

void rs2_capture_set_reader(Rs2CaptureReader fn) { reader = fn; }

bool rs2_capture_read(Rs2CaptureFrame &frame) {
	if (reader) return reader(frame) && valid_frame(frame);
#if RS2_HAVE_OPENGL && RS2_HAVE_SDL2
	SDL_Window *window = SDL_GL_GetCurrentWindow();
	if (!window || !SDL_GL_GetCurrentContext()) return false;
	int w, h;
	if (!rs2_window_target_size(w, h)) return false;
	if (!frame.resize(w, h)) return false;
	GLint alignment;
	glGetIntegerv(GL_PACK_ALIGNMENT, &alignment);
	glPixelStorei(GL_PACK_ALIGNMENT, 4);
	glReadPixels(0, 0, w, h, GL_BGR, GL_UNSIGNED_BYTE, frame.data.data());
	glPixelStorei(GL_PACK_ALIGNMENT, alignment);
	return glGetError() == GL_NO_ERROR;
#else
	return false;
#endif
}

bool rs2_capture_supersample(Rs2CaptureFrame &frame, int width, int height, int scale,
                             int tile_size, const Rs2CaptureDraw &draw) {
	if (!draw || (scale != 2 && scale != 4 && scale != 8) ||
	    tile_size <= 0 || tile_size % scale || !frame.resize(width, height)) return false;
	// Keep memory bounded even at 8x. Extend the projection for the last
	// partial row/column and crop *after* averaging so all pixels have the
	// same sample spacing. GL and the BMP writer both start at the bottom.
	const int side = tile_size / scale;
	const auto tiles = [&]() {
		Rs2CaptureFrame tile;
		if (!tile.resize(tile_size, tile_size)) return false;
		for (int y = 0; y < height; y += side) {
			for (int x = 0; x < width; x += side) {
				draw(float(x) / width - 0.5f, float(x + side) / width - 0.5f,
				     float(y) / height - 0.5f, float(y + side) / height - 0.5f);
				if (!rs2_capture_read(tile) || tile.width != tile_size || tile.height != tile_size)
					return false;
				shrink(tile, scale, frame, x, y);
			}
		}
		return true;
	};
	if (reader) return tiles();
#if RS2_HAVE_OPENGL && RS2_HAVE_SDL2
	return rs2_window_offscreen(tile_size, tile_size, tiles);
#else
	return false;
#endif
}

bool rs2_capture_next(const char *base, Rs2CaptureKind kind, int &index) {
	char path[RS2_PATH_MAX];
	while (filename(path, base, kind, index)) {
		std::error_code ec;
		const auto status = std::filesystem::symlink_status(path, ec);
		if (status.type() == std::filesystem::file_type::not_found) return true;
		if (ec) return false;
		++index;
	}
	return false;
}

bool rs2_capture_bmp(const char *base, Rs2CaptureKind kind, int &index,
                     const Rs2CaptureFrame &image) {
	if (!valid_frame(image) || kind == Rs2CaptureKind::Avi) return false;
	char path[RS2_PATH_MAX];
	std::FILE *file = create_file(path, base, kind, index);
	if (!file) return false;
	Writer out{file};
	out.bytes("BM", 2);
	out.u32(54 + image.data.size()); out.u32(0); out.u32(54);
	out.bitmap(image.width, image.height, image.data.size());
	out.bytes(image.data.data(), image.data.size());
	if (std::fclose(file) != 0 || !out.ok) {
		std::remove(path);
		return false;
	}
	++index;
	return true;
}

bool Rs2VideoCapture::begin(const char *base, bool avi, int downsample) {
	if (!base || !*base || downsample < 0 || downsample > 2 || !base_dir.empty()) return false;
	char path[RS2_PATH_MAX];
	if (!rs2_path_join(path, sizeof(path), base, "Video") || !rs2_is_dir(path)) return false;
	avi_index = 0;
	if (avi && !rs2_capture_next(base, Rs2CaptureKind::Avi, avi_index)) return false;
	base_dir = base;
	use_avi = avi;
	scale = 1 << downsample;
	return true;
}

bool Rs2VideoCapture::append(const Rs2CaptureFrame &image, int &frame) {
	if (base_dir.empty() || !valid_frame(image) || frame < 0 || frame == INT32_MAX) return false;
	const Rs2CaptureFrame *output = &image;
	if (scale > 1 && image.width % scale == 0 && image.height % scale == 0) {
		if (!small.resize(image.width / scale, image.height / scale)) return false;
		shrink(image, scale, small, 0, 0);
		output = &small;
	}
	if (!use_avi) return rs2_capture_bmp(base_dir.c_str(), Rs2CaptureKind::Frame, frame, *output);
	if (!append_avi(*output)) return false;
	++frame;
	return true;
}

bool Rs2VideoCapture::append_avi(const Rs2CaptureFrame &image) {
	const unsigned bytes = image.data.size();
	// AVI 1.0 readers commonly use signed 32-bit offsets. Split recordings
	// at a frame boundary, including when a resize changes the format.
	if (file && (width != image.width || height != image.height ||
	             avi_size(bytes, frames + 1) > INT32_MAX) && !close_avi()) return false;
	if (!file) {
		char path[RS2_PATH_MAX];
		file = create_file(path, base_dir.c_str(), Rs2CaptureKind::Avi, avi_index);
		if (!file) return false;
		width = image.width;
		height = image.height;
		frames = 0;
		Writer header{file};
		avi_header(header, width, height, bytes, 0);
		if (!header.ok) return false;
	}
	Writer out{file};
	out.tag("00db"); out.u32(bytes); out.bytes(image.data.data(), bytes);
	if (!out.ok) return false;
	++frames;
	return true;
}

bool Rs2VideoCapture::close_avi() {
	if (!file) return true;
	const unsigned bytes = ((width * 3 + 3) & ~3) * height;
	Writer out{file};
	out.tag("idx1"); out.u32(frames * 16);
	for (unsigned i = 0; i < frames; ++i) {
		out.tag("00db"); out.u32(0x10); out.u32(4 + i * (8 + bytes)); out.u32(bytes);
	}
	if (std::fseek(file, 0, SEEK_SET) == 0) avi_header(out, width, height, bytes, frames);
	else out.ok = false;
	const bool ok = std::fclose(file) == 0 && out.ok;
	file = nullptr;
	++avi_index;
	return ok;
}

bool Rs2VideoCapture::finish() {
	base_dir.clear();
	return close_avi();
}
