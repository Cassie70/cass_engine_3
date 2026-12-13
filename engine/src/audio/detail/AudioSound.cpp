module;
#include <miniaudio/miniaudio.h>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <format>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

module cass.engine.audio.detail.audio_sound;

namespace cass::engine::detail {
namespace {

std::string pathToUtf8(const std::filesystem::path &path) {
  const std::u8string utf8Path = path.u8string();
  return {utf8Path.begin(), utf8Path.end()};
}

void throwAudioError(const char *operation, ma_result result) {
  throw std::runtime_error(std::format(
    "{}: {}.", operation, ma_result_description(result)
  ));
}

} // namespace

AudioSound::AudioSound(
  ma_engine &engine, ma_sound_group &group,
  const std::filesystem::path &path, const AudioSoundOptions &options
) {
  const ma_uint32 flags =
    options.streaming ? MA_SOUND_FLAG_STREAM : MA_SOUND_FLAG_DECODE;
  ma_result result;

#ifdef _WIN32
  result = ma_sound_init_from_file_w(
    &engine, path.c_str(), flags, &group, nullptr, &m_sound
  );
#else
  const std::string nativePath = path.string();
  result = ma_sound_init_from_file(
    &engine, nativePath.c_str(), flags, &group, nullptr, &m_sound
  );
#endif

  if (result != MA_SUCCESS) {
    throw std::runtime_error(std::format(
      "Failed to load audio file '{}': {}.", pathToUtf8(path),
      ma_result_description(result)
    ));
  }
  m_initialized = true;

  ma_uint32 channels = 0;
  result = ma_sound_get_data_format(
    &m_sound, nullptr, &channels, nullptr, nullptr, 0
  );
  if (result != MA_SUCCESS) {
    ma_sound_uninit(&m_sound);
    m_initialized = false;
    throw std::runtime_error(std::format(
      "Failed to read audio format for '{}': {}.", pathToUtf8(path),
      ma_result_description(result)
    ));
  }

  switch (options.spatialization) {
  case AudioSpatialization::Auto:
    m_spatialized = channels == 1;
    break;
  case AudioSpatialization::Disabled:
    m_spatialized = false;
    break;
  case AudioSpatialization::Enabled:
    if (channels != 1) {
      ma_sound_uninit(&m_sound);
      m_initialized = false;
      throw std::invalid_argument(
        "3D spatialization requires a mono audio file; stereo files are 2D."
      );
    }
    m_spatialized = true;
    break;
  default:
    ma_sound_uninit(&m_sound);
    m_initialized = false;
    throw std::invalid_argument("Invalid audio spatialization mode.");
  }

  ma_sound_set_spatialization_enabled(
    &m_sound, m_spatialized ? MA_TRUE : MA_FALSE
  );
  ma_sound_set_volume(&m_sound, options.volume);
  ma_sound_set_pitch(&m_sound, options.pitch);
  ma_sound_set_looping(&m_sound, options.looping ? MA_TRUE : MA_FALSE);
}

AudioSound::~AudioSound() {
  if (m_initialized) {
    ma_sound_uninit(&m_sound);
  }
}

void AudioSound::play() {
  rewind();
  const ma_result result = ma_sound_start(&m_sound);
  if (result != MA_SUCCESS) {
    throwAudioError("Failed to play sound", result);
  }
}

void AudioSound::stop() {
  const ma_result result = ma_sound_stop(&m_sound);
  if (result != MA_SUCCESS) {
    throwAudioError("Failed to stop sound", result);
  }
}

void AudioSound::rewind() {
  const ma_result result = ma_sound_seek_to_pcm_frame(&m_sound, 0);
  if (result != MA_SUCCESS) {
    throwAudioError("Failed to rewind sound", result);
  }
}

bool AudioSound::isPlaying() const {
  return ma_sound_is_playing(&m_sound) == MA_TRUE;
}

void AudioSound::setVolume(float volume) {
  if (!std::isfinite(volume) || volume < 0.0f) {
    throw std::invalid_argument(
      "Sound volume must be finite and non-negative."
    );
  }
  ma_sound_set_volume(&m_sound, volume);
}

void AudioSound::setPitch(float pitch) {
  if (!std::isfinite(pitch) || pitch <= 0.0f) {
    throw std::invalid_argument(
      "Sound pitch must be finite and greater than zero."
    );
  }
  ma_sound_set_pitch(&m_sound, pitch);
}

void AudioSound::setLooping(bool looping) {
  ma_sound_set_looping(&m_sound, looping ? MA_TRUE : MA_FALSE);
}

void AudioSound::setPosition(const Vec3 &position) {
  if (!m_spatialized) {
    throw std::logic_error("Only spatialized mono sounds have a 3D position.");
  }
  ma_sound_set_position(&m_sound, position.x, position.y, position.z);
}

} // namespace cass::engine::detail
