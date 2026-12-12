// PCM interning and per-wave playback. Without an OpenAL context, operations
// are recorded so the check preset never needs an audio device.

#pragma once

#include "wav_pcm.h"

struct Rs2AudioBuffer;

// Opaque interned PCM buffer. Null is invalid (bad PCM / null args).
using Rs2AudioBufferHandle = const Rs2AudioBuffer *;

struct Rs2AudioPlayRecord {
	Rs2AudioBufferHandle buffer;
	int playing;    // 1 after play, 0 after stop
	int ms;         // Play(ms): <0 looping from 0, else start offset
	int volume_db;  // hundredths of a dB; 0 is DS-style max
	float x, y, z;  // source position, meters
	bool spatial;   // CWaveArray temporarily changes svs.f3D at load time
};

struct Rs2AudioPlacement {
	float x, y, z;
	float reference_distance;
	float rolloff;
};

Rs2AudioPlacement rs2_audio_placement(const Rs2AudioPlayRecord &source);

// Multiple wheel and UI sounds can overlap while sharing the same PCM.
struct Rs2AudioSource {
	Rs2AudioPlayRecord state{};
	void play(int ms);
	void stop();
	void set_volume(int db);
	void set_pos(float x, float y, float z);
	bool playing();
};

bool rs2_audio_open();
bool rs2_audio_is_open();
void rs2_audio_close();
void rs2_audio_set_master_volume(int db);
int rs2_audio_stub_master_volume();

struct Rs2AudioListener {
	float px, py, pz;  // listener position, meters
	float dx, dy, dz;  // forward
	float ux, uy, uz;  // up
	float distance_factor;
};

// Intern Load-ready PCM (Rs2WavPcm after #81 / #86). Same format + payload
// returns the same handle. Non-PCM, empty payload, or broken fields fail.
bool rs2_audio_intern(const Rs2WavPcm *pcm, Rs2AudioBufferHandle *out);

const Rs2WavPcm *rs2_audio_buffer_pcm(Rs2AudioBufferHandle buf);

// Buffer-only clients use one default source per buffer.
void rs2_audio_play(Rs2AudioBufferHandle buf, int ms);
void rs2_audio_stop(Rs2AudioBufferHandle buf);
void rs2_audio_set_volume(Rs2AudioBufferHandle buf, int db);
void rs2_audio_set_pos(Rs2AudioBufferHandle buf, float x, float y, float z);
void rs2_audio_set_listener_pos(float x, float y, float z);
void rs2_audio_set_listener_dir(float dx, float dy, float dz, float ux, float uy,
                                float uz);
void rs2_audio_set_listener_sens(float f);

const Rs2AudioPlayRecord *rs2_audio_stub_last();
const Rs2AudioListener *rs2_audio_stub_listener();

// Backend hooks for the buffer-only API.

void rs2_audio_backend_reset();
bool rs2_audio_backend_intern(const Rs2WavPcm *pcm, Rs2AudioBufferHandle *out);
void rs2_audio_backend_play(Rs2AudioBufferHandle buf, int ms);
void rs2_audio_backend_stop(Rs2AudioBufferHandle buf);
void rs2_audio_backend_set_volume(Rs2AudioBufferHandle buf, int db);
void rs2_audio_backend_set_pos(Rs2AudioBufferHandle buf, float x, float y,
                               float z);
void rs2_audio_backend_set_listener_pos(float x, float y, float z);
void rs2_audio_backend_set_listener_dir(float dx, float dy, float dz, float ux,
                                        float uy, float uz);
void rs2_audio_backend_set_listener_sens(float f);
