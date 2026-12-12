// BMP and uncompressed 30 fps DIB AVI use the same bottom-up BGR rows.
#pragma once

#include <cstdio>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

struct Rs2CaptureFrame {
	int width = 0, height = 0;
	std::vector<unsigned char> data;
	bool resize(int w, int h);
	int pitch() const { return (width * 3 + 3) & ~3; }
};

enum class Rs2CaptureKind { Picture, Frame, Avi };

bool rs2_capture_read(Rs2CaptureFrame &frame);
// The camera's full projection spans [-0.5, 0.5] on both axes.
using Rs2CaptureDraw = std::function<void(float left, float right, float bottom, float top)>;
bool rs2_capture_supersample(Rs2CaptureFrame &frame, int width, int height, int scale,
                             int tile_size, const Rs2CaptureDraw &draw);
using Rs2CaptureReader = bool (*)(Rs2CaptureFrame &);
void rs2_capture_set_reader(Rs2CaptureReader reader);
bool rs2_capture_next(const char *base, Rs2CaptureKind kind, int &index);
bool rs2_capture_bmp(const char *base, Rs2CaptureKind kind, int &index,
                     const Rs2CaptureFrame &image);

class Rs2VideoCapture {
public:
	Rs2VideoCapture() = default;
	Rs2VideoCapture(const Rs2VideoCapture &) = delete;
	Rs2VideoCapture &operator=(const Rs2VideoCapture &) = delete;
	~Rs2VideoCapture() { finish(); }
	bool begin(const char *base, bool avi, int downsample);
	bool append(const Rs2CaptureFrame &image, int &frame);
	bool finish();

private:
	bool close_avi();
	bool append_avi(const Rs2CaptureFrame &frame);

	std::string base_dir;
	bool use_avi = false;
	int scale = 1;
	Rs2CaptureFrame small;
	std::FILE *file = nullptr;
	int avi_index = 0;
	int width = 0, height = 0;
	std::uint32_t frames = 0;
};
