// Runtime only. OpenAL Soft CI uses its null driver. All samples are silence
// and the listener is muted even when run with the macOS system framework.
#include "rs2_audio.h"

#ifdef __APPLE__
#define OPENAL_DEPRECATED
#endif
#include <al.h>
#include <chrono>
#include <cstdio>
#include <thread>

unsigned rs2_audio_smoke_source(Rs2AudioSource *source);

namespace {

bool source_properties(Rs2AudioSource *wheel, Rs2AudioSource *ui) {
	const ALuint a = rs2_audio_smoke_source(wheel), b = rs2_audio_smoke_source(ui);
	if (!a || !b || a == b) return false;
	ALint a_buffer = 0, b_buffer = 0, looping = 0, relative = 0;
	ALfloat pos[3]{}, gain = 0, reference = 0, rolloff = 0, ui_rolloff = 1;
	ALint offset = 0;
	alGetSourcei(a, AL_BUFFER, &a_buffer);
	alGetSourcei(b, AL_BUFFER, &b_buffer);
	alGetSourcei(a, AL_LOOPING, &looping);
	alGetSourcei(b, AL_SOURCE_RELATIVE, &relative);
	alGetSourcefv(a, AL_POSITION, pos);
	alGetSourcef(a, AL_GAIN, &gain);
	alGetSourcef(a, AL_REFERENCE_DISTANCE, &reference);
	alGetSourcef(a, AL_ROLLOFF_FACTOR, &rolloff);
	alGetSourcef(b, AL_ROLLOFF_FACTOR, &ui_rolloff);
	// On the macOS mixer the cursor remains zero until the first audio block.
	// Check the first non-zero offset, before normal playback reaches 100 ms.
	const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(80);
	do {
		alGetSourcei(b, AL_SAMPLE_OFFSET, &offset);
		if (offset) break;
		std::this_thread::sleep_for(std::chrono::milliseconds(1));
	} while (std::chrono::steady_clock::now() < deadline);
	if (a_buffer != 0 && a_buffer == b_buffer && looping && relative &&
	    pos[0] == 40 && pos[1] == 50 && pos[2] == -60 &&
	    reference == 10 && rolloff == 1 && ui_rolloff == 0 &&
	    gain > 0.501f && gain < 0.502f && offset >= 2205) return true;
	std::fprintf(stderr, "rs2_audio_smoke: buffers %d/%d, loop %d, relative %d, "
	             "pos %f,%f,%f, gain %f, offset %d, reference %f, rolloff %f/%f\n",
	             a_buffer, b_buffer, looping, relative, pos[0], pos[1], pos[2], gain,
	             offset, reference, rolloff, ui_rolloff);
	return false;
}

bool completed_sound_is_released(Rs2AudioBufferHandle buffer) {
	Rs2AudioSource first{}, next{};
	first.state.buffer = next.state.buffer = buffer;
	first.play(1850); // Last 150 ms of the silent clip.
	const ALuint id = rs2_audio_smoke_source(&first);
	if (!id) return false;
	const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
	ALint state = 0;
	do {
		alGetSourcei(id, AL_SOURCE_STATE, &state);
		if (state == AL_STOPPED) break;
		std::this_thread::sleep_for(std::chrono::milliseconds(5));
	} while (std::chrono::steady_clock::now() < deadline);
	// Plugin one-shots need not poll the status of their previous sound.
	next.play(0);
	const bool ok = state == AL_STOPPED && !rs2_audio_smoke_source(&first) &&
	                !first.playing() && next.playing();
	if (!ok) std::fprintf(stderr, "rs2_audio_smoke: ended voice still allocated, state %d\n", state);
	first.stop();
	next.stop();
	return ok;
}

bool playback() {
	rs2_audio_set_master_volume(-10000);
	rs2_audio_set_listener_pos(1, 2, 3);
	rs2_audio_set_listener_dir(0, 0, 1, 0, 1, 0);
	rs2_audio_set_listener_sens(10);
	ALfloat pos[3]{}, direction[6]{}, gain = 1;
	alGetListenerfv(AL_POSITION, pos);
	alGetListenerfv(AL_ORIENTATION, direction);
	alGetListenerf(AL_GAIN, &gain);
	if (alGetError() != AL_NO_ERROR || pos[0] != 10 || pos[1] != 20 || pos[2] != -30 ||
	    direction[2] != -1 || direction[4] != 1 || gain != 0) return false;

	Rs2WavPcm pcm{RS2_WAV_FORMAT_PCM, 1, 22050, 22050, 1, 8, {}};
	pcm.pcm.assign(44100, 0x80);
	Rs2AudioBufferHandle buffer = nullptr;
	if (!rs2_audio_intern(&pcm, &buffer)) return false;
	Rs2AudioSource wheel{}, ui{};
	wheel.state.buffer = ui.state.buffer = buffer;
	wheel.state.spatial = true;
	wheel.set_pos(4, 5, 6);
	wheel.set_volume(-600);
	wheel.play(-1);
	ui.play(100);
	const bool concurrent = wheel.playing() && ui.playing() && source_properties(&wheel, &ui);
	ui.stop();
	const bool reclaimed = completed_sound_is_released(buffer);
	wheel.set_pos(5, 6, 7);
	wheel.set_volume(-1000);
	rs2_audio_set_listener_sens(2);
	ALfloat reference = 0;
	const ALuint source = rs2_audio_smoke_source(&wheel);
	alGetSourcef(source, AL_REFERENCE_DISTANCE, &reference);
	alGetSourcefv(source, AL_POSITION, pos);
	alGetSourcef(source, AL_GAIN, &gain);
	const bool separate = wheel.playing() && !ui.playing() && reference == 2 &&
	                      pos[0] == 10 && pos[1] == 12 && pos[2] == -14 &&
	                      gain > 0.316f && gain < 0.317f;
	wheel.stop();
	return concurrent && reclaimed && separate && !wheel.playing() && alGetError() == AL_NO_ERROR;
}

}  // namespace

int main() {
	if (!rs2_audio_open() || !rs2_audio_is_open()) {
		std::fprintf(stderr, "rs2_audio_smoke: OpenAL unavailable\n");
		return 1;
	}
	const bool ok = playback();
	rs2_audio_close();
	if (!ok || rs2_audio_is_open()) {
		std::fprintf(stderr, "rs2_audio_smoke: listener or playback failed\n");
		return 1;
	}
	return 0;
}
