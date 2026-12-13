module;
#include <miniaudio/miniaudio.h>
#include <cmath>
#include <format>
#include <stdexcept>
#include <utility>

module cass.engine.audio.detail.audio_channel;

namespace cass::engine::detail {

AudioChannel::AudioChannel(ma_engine &engine, float initialVolume) {
  if (!std::isfinite(initialVolume) || initialVolume < 0.0f) {
    throw std::invalid_argument(
      "Audio channel volume must be finite and non-negative."
    );
  }

  const ma_result result =
    ma_sound_group_init(&engine, 0, nullptr, &m_group);
  if (result != MA_SUCCESS) {
    throw std::runtime_error(std::format(
      "Failed to initialize audio channel: {}.", ma_result_description(result)
    ));
  }
  m_initialized = true;
  ma_sound_group_set_volume(&m_group, initialVolume);
}

AudioChannel::~AudioChannel() {
  if (m_initialized) {
    ma_sound_group_uninit(&m_group);
  }
}

void AudioChannel::setVolume(float volume) {
  if (!std::isfinite(volume) || volume < 0.0f) {
    throw std::invalid_argument(
      "Audio channel volume must be finite and non-negative."
    );
  }
  ma_sound_group_set_volume(&m_group, volume);
}

} // namespace cass::engine::detail
