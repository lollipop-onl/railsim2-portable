#include "rs2_audio.h"

#include <cmath>
#include <memory>
#include <vector>

#ifndef RS2_HAVE_OPENAL
#define RS2_HAVE_OPENAL 0
#endif

#if RS2_HAVE_OPENAL
#include <limits>
#include <unordered_map>
#ifdef __APPLE__
#define OPENAL_DEPRECATED
#endif
#include <al.h>
#include <alc.h>
#endif

struct Rs2AudioBuffer {
	Rs2WavPcm pcm;
	Rs2AudioSource source;
	~Rs2AudioBuffer() { source.stop(); }
};

namespace {

std::vector<std::unique_ptr<Rs2AudioBuffer>> g_intern;
Rs2AudioPlayRecord g_last{};
Rs2AudioListener g_listener{
    0.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 1.f, 0.f, 1.f,
};
int g_master = 0;

#if RS2_HAVE_OPENAL
struct Output {
	ALCdevice *device;
	ALCcontext *context;
	std::unordered_map<Rs2AudioBufferHandle, ALuint> buffers;
	std::unordered_map<Rs2AudioSource *, ALuint> sources;
};

// CApp owns the context and may release it during static destruction.
Output *g_output = nullptr;

float gain(int hundredths_db) {
	if (hundredths_db <= -10000) return 0.f;
	return hundredths_db >= 0 ? 1.f : std::pow(10.f, hundredths_db / 2000.f);
}

ALuint upload(Rs2AudioBufferHandle buffer) {
	const auto found = g_output->buffers.find(buffer);
	if (found != g_output->buffers.end()) return found->second;
	const auto &pcm = buffer->pcm;
	if (pcm.nChannels > 2 || pcm.pcm.size() > std::numeric_limits<ALsizei>::max() ||
	    pcm.nSamplesPerSec > std::numeric_limits<ALsizei>::max()) return 0;
	const bool mono = pcm.nChannels == 1;
	const ALenum format = pcm.wBitsPerSample == 8
	    ? (mono ? AL_FORMAT_MONO8 : AL_FORMAT_STEREO8)
	    : (mono ? AL_FORMAT_MONO16 : AL_FORMAT_STEREO16);
	ALuint id = 0;
	alGenBuffers(1, &id);
	if (alGetError() != AL_NO_ERROR) return 0;
	alBufferData(id, format, pcm.pcm.data(), static_cast<ALsizei>(pcm.pcm.size()),
	             static_cast<ALsizei>(pcm.nSamplesPerSec));
	if (alGetError() != AL_NO_ERROR) {
		alDeleteBuffers(1, &id);
		return 0;
	}
	g_output->buffers.emplace(buffer, id);
	return id;
}

ALuint active(Rs2AudioSource *source) {
	if (!g_output) return 0;
	const auto it = g_output->sources.find(source);
	return it == g_output->sources.end() ? 0 : it->second;
}

void release_source(Rs2AudioSource *source) {
	if (const ALuint id = active(source)) {
		alSourceStop(id);
		alDeleteSources(1, &id);
		g_output->sources.erase(source);
	}
}

void release_finished() {
	// SoundEffect one-shots do not poll GetStatus. Their sources would
	// otherwise occupy mixer slots until the scenery object was removed.
	auto &sources = g_output->sources;
	for (auto it = sources.begin(); it != sources.end();) {
		ALint status = 0;
		alGetSourcei(it->second, AL_SOURCE_STATE, &status);
		if (status != AL_STOPPED) {
			++it;
			continue;
		}
		alDeleteSources(1, &it->second);
		it->first->state.playing = 0;
		it = sources.erase(it);
	}
}

void place(ALuint id, const Rs2AudioPlayRecord &source) {
	const auto p = rs2_audio_placement(source);
	alSource3f(id, AL_POSITION, p.x, p.y, p.z);
	alSourcef(id, AL_REFERENCE_DISTANCE, p.reference_distance);
	alSourcef(id, AL_ROLLOFF_FACTOR, p.rolloff);
}

bool start(Rs2AudioSource *source) {
	release_source(source);
	const auto &s = source->state;
	const auto &pcm = s.buffer->pcm;
	if (s.ms > 0 && static_cast<std::uint64_t>(s.ms) * pcm.nAvgBytesPerSec >=
	                    pcm.pcm.size() * 1000ull) return false;
	alGetError();
	const ALuint buffer = upload(s.buffer);
	if (!buffer) return false;
	release_finished();
	ALuint id = 0;
	alGenSources(1, &id);
	if (alGetError() != AL_NO_ERROR) return false;
	alSourcei(id, AL_BUFFER, buffer);
	alSourcei(id, AL_LOOPING, s.ms < 0 ? AL_TRUE : AL_FALSE);
	alSourcei(id, AL_SOURCE_RELATIVE, s.spatial ? AL_FALSE : AL_TRUE);
	// Apple's OpenAL drops offsets set on an initial source. Keep the source
	// muted until the seek has been applied to the playing source.
	alSourcef(id, AL_GAIN, s.ms > 0 ? 0.f : gain(s.volume_db));
	place(id, s);
	alSourcePlay(id);
	if (s.ms > 0) {
		const auto frame = static_cast<std::uint64_t>(s.ms) * pcm.nSamplesPerSec / 1000;
		alSourcei(id, AL_SAMPLE_OFFSET, static_cast<ALint>(frame));
		alSourcef(id, AL_GAIN, gain(s.volume_db));
	}
	if (alGetError() != AL_NO_ERROR) {
		alDeleteSources(1, &id);
		return false;
	}
	g_output->sources.emplace(source, id);
	return true;
}
#endif

bool pcm_fields_ok(const Rs2WavPcm *pcm) {
	if (!pcm) return false;
	if (pcm->wFormatTag != RS2_WAV_FORMAT_PCM) return false;
	if (pcm->nChannels == 0 || pcm->nSamplesPerSec == 0) return false;
	if (pcm->wBitsPerSample != 8 && pcm->wBitsPerSample != 16) return false;
	const std::uint16_t align = static_cast<std::uint16_t>(
	    (pcm->wBitsPerSample / 8u) * pcm->nChannels);
	if (align == 0 || pcm->nBlockAlign != align) return false;
	if (pcm->nAvgBytesPerSec != pcm->nSamplesPerSec * align) return false;
	if (pcm->pcm.empty()) return false;
	if (pcm->pcm.size() % align != 0) return false;
	return true;
}

bool pcm_same(const Rs2WavPcm &a, const Rs2WavPcm &b) {
	return a.wFormatTag == b.wFormatTag && a.nChannels == b.nChannels &&
	       a.nSamplesPerSec == b.nSamplesPerSec &&
	       a.nAvgBytesPerSec == b.nAvgBytesPerSec &&
	       a.nBlockAlign == b.nBlockAlign &&
	       a.wBitsPerSample == b.wBitsPerSample && a.pcm == b.pcm;
}

Rs2AudioBuffer *mutable_buf(Rs2AudioBufferHandle buf) {
	for (auto &owned : g_intern) {
		if (owned.get() == buf) return owned.get();
	}
	return nullptr;
}

}  // namespace

Rs2AudioPlacement rs2_audio_placement(const Rs2AudioPlayRecord &source) {
	if (!source.spatial) return {0.f, 0.f, 0.f, 1.f, 0.f};
	// DirectSound measures minimum distance in world units. The default
	// one-unit radius must scale with the positions, even at SetListenerSens(10).
	const float f = g_listener.distance_factor;
	return {source.x * f, source.y * f, -source.z * f, f, 1.f};
}

#if defined(RS2_AUDIO_SMOKE)
unsigned rs2_audio_smoke_source(Rs2AudioSource *source) { return active(source); }
#endif

bool rs2_audio_open() {
#if RS2_HAVE_OPENAL
	if (g_output) return true;
	ALCdevice *device = alcOpenDevice(nullptr);
	if (!device) return false;
	ALCcontext *context = alcCreateContext(device, nullptr);
	if (!context || !alcMakeContextCurrent(context)) {
		if (context) alcDestroyContext(context);
		alcCloseDevice(device);
		return false;
	}
	g_output = new Output{device, context, {}, {}};
	return true;
#else
	return false;
#endif
}

bool rs2_audio_is_open() {
#if RS2_HAVE_OPENAL
	return g_output != nullptr;
#else
	return false;
#endif
}

void rs2_audio_close() {
#if RS2_HAVE_OPENAL
	if (!g_output) return;
	for (const auto &s : g_output->sources) {
		alSourceStop(s.second);
		alDeleteSources(1, &s.second);
		s.first->state.playing = 0;
	}
	for (const auto &b : g_output->buffers) alDeleteBuffers(1, &b.second);
	alcMakeContextCurrent(nullptr);
	alcDestroyContext(g_output->context);
	alcCloseDevice(g_output->device);
	delete g_output;
	g_output = nullptr;
#endif
}

void rs2_audio_set_master_volume(int db) {
	g_master = db;
#if RS2_HAVE_OPENAL
	if (g_output) alListenerf(AL_GAIN, gain(db));
#endif
}

int rs2_audio_stub_master_volume() { return g_master; }

void Rs2AudioSource::play(int ms) {
	if (!state.buffer) return;
	state.ms = ms;
	state.playing = 1;
#if RS2_HAVE_OPENAL
	if (g_output) state.playing = start(this);
#endif
	g_last = state;
}

void Rs2AudioSource::stop() {
	if (!state.buffer) return;
#if RS2_HAVE_OPENAL
	release_source(this);
#endif
	state.playing = 0;
	g_last = state;
}

void Rs2AudioSource::set_volume(int db) {
	if (!state.buffer) return;
	state.volume_db = db;
#if RS2_HAVE_OPENAL
	if (const ALuint id = active(this)) alSourcef(id, AL_GAIN, gain(db));
#endif
	g_last = state;
}

void Rs2AudioSource::set_pos(float x, float y, float z) {
	if (!state.buffer) return;
	state.x = x;
	state.y = y;
	state.z = z;
#if RS2_HAVE_OPENAL
	if (const ALuint id = active(this)) {
		const auto p = rs2_audio_placement(state);
		alSource3f(id, AL_POSITION, p.x, p.y, p.z);
	}
#endif
	g_last = state;
}

bool Rs2AudioSource::playing() {
#if RS2_HAVE_OPENAL
	if (g_output) {
		ALint status = AL_STOPPED;
		if (const ALuint id = active(this)) alGetSourcei(id, AL_SOURCE_STATE, &status);
		if (status != AL_PLAYING) {
			release_source(this);
			state.playing = 0;
		}
	}
#endif
	return state.playing != 0;
}

void rs2_audio_backend_reset() {
	rs2_audio_close();
	g_master = 0;
	g_intern.clear();
	g_last = Rs2AudioPlayRecord{};
	g_listener = Rs2AudioListener{
	    0.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 1.f, 0.f, 1.f,
	};
}

bool rs2_audio_backend_intern(const Rs2WavPcm *pcm, Rs2AudioBufferHandle *out) {
	if (!out) return false;
	*out = nullptr;
	if (!pcm_fields_ok(pcm)) return false;

	for (const auto &owned : g_intern) {
		if (pcm_same(owned->pcm, *pcm)) {
			*out = owned.get();
			return true;
		}
	}

	auto buf = std::make_unique<Rs2AudioBuffer>();
	buf->pcm = *pcm;
	buf->source.state.buffer = buf.get();
	buf->source.state.spatial = true;
	*out = buf.get();
	g_intern.emplace_back(std::move(buf));
	return true;
}

void rs2_audio_backend_play(Rs2AudioBufferHandle buf, int ms) {
	if (auto *b = mutable_buf(buf)) b->source.play(ms);
}

void rs2_audio_backend_stop(Rs2AudioBufferHandle buf) {
	if (auto *b = mutable_buf(buf)) b->source.stop();
}

void rs2_audio_backend_set_volume(Rs2AudioBufferHandle buf, int db) {
	if (auto *b = mutable_buf(buf)) b->source.set_volume(db);
}

void rs2_audio_backend_set_pos(Rs2AudioBufferHandle buf, float x, float y,
                               float z) {
	if (auto *b = mutable_buf(buf)) b->source.set_pos(x, y, z);
}

void rs2_audio_backend_set_listener_pos(float x, float y, float z) {
	g_listener.px = x;
	g_listener.py = y;
	g_listener.pz = z;
#if RS2_HAVE_OPENAL
	const float f = g_listener.distance_factor;
	if (g_output) alListener3f(AL_POSITION, x * f, y * f, -z * f);
#endif
}

void rs2_audio_backend_set_listener_dir(float dx, float dy, float dz, float ux,
                                        float uy, float uz) {
	g_listener.dx = dx;
	g_listener.dy = dy;
	g_listener.dz = dz;
	g_listener.ux = ux;
	g_listener.uy = uy;
	g_listener.uz = uz;
#if RS2_HAVE_OPENAL
	const ALfloat orientation[] = {dx, dy, -dz, ux, uy, -uz};
	if (g_output) alListenerfv(AL_ORIENTATION, orientation);
#endif
}

void rs2_audio_backend_set_listener_sens(float f) {
	if (!(f > 0.f) || !std::isfinite(f)) return;
	g_listener.distance_factor = f;
#if RS2_HAVE_OPENAL
	if (!g_output) return;
	rs2_audio_backend_set_listener_pos(g_listener.px, g_listener.py, g_listener.pz);
	for (const auto &s : g_output->sources) place(s.second, s.first->state);
#endif
}

bool rs2_audio_intern(const Rs2WavPcm *pcm, Rs2AudioBufferHandle *out) {
	return rs2_audio_backend_intern(pcm, out);
}

const Rs2WavPcm *rs2_audio_buffer_pcm(Rs2AudioBufferHandle buf) {
	return buf ? &buf->pcm : nullptr;
}

void rs2_audio_play(Rs2AudioBufferHandle buf, int ms) {
	rs2_audio_backend_play(buf, ms);
}

void rs2_audio_stop(Rs2AudioBufferHandle buf) {
	rs2_audio_backend_stop(buf);
}

void rs2_audio_set_volume(Rs2AudioBufferHandle buf, int db) {
	rs2_audio_backend_set_volume(buf, db);
}

void rs2_audio_set_pos(Rs2AudioBufferHandle buf, float x, float y, float z) {
	rs2_audio_backend_set_pos(buf, x, y, z);
}

void rs2_audio_set_listener_pos(float x, float y, float z) {
	rs2_audio_backend_set_listener_pos(x, y, z);
}

void rs2_audio_set_listener_dir(float dx, float dy, float dz, float ux, float uy,
                                float uz) {
	rs2_audio_backend_set_listener_dir(dx, dy, dz, ux, uy, uz);
}

void rs2_audio_set_listener_sens(float f) {
	rs2_audio_backend_set_listener_sens(f);
}

const Rs2AudioPlayRecord *rs2_audio_stub_last() { return &g_last; }

const Rs2AudioListener *rs2_audio_stub_listener() { return &g_listener; }
