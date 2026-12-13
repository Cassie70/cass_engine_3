#pragma once

#include "audio/AudioTypes.hpp"
#include "miniaudio/miniaudio.h"
#include <filesystem>

namespace cass::engine::detail {

class AudioSound {
public:
  AudioSound(
    ma_engine &engine, ma_sound_group &group,
    const std::filesystem::path &path, const AudioSoundOptions &options
  );
  ~AudioSound();

  AudioSound(const AudioSound &) = delete;
  AudioSound &operator=(const AudioSound &) = delete;

  void play();
  void stop();
  void rewind();
  bool isPlaying() const;
  bool isSpatialized() const noexcept { return m_spatialized; }

  void setVolume(float volume);
  void setPitch(float pitch);
  void setLooping(bool looping);
  void setPosition(const Vec3 &position);

private:
  ma_sound m_sound{};
  bool m_initialized = false;
  bool m_spatialized = false;
};

} // namespace cass::engine::detail
