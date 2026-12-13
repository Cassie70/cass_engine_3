module;
#include <miniaudio/miniaudio.h>

export module cass.engine.audio.detail.audio_channel;

export namespace cass::engine::detail {

class AudioChannel {
public:
  AudioChannel(ma_engine &engine, float initialVolume);
  ~AudioChannel();

  AudioChannel(const AudioChannel &) = delete;
  AudioChannel &operator=(const AudioChannel &) = delete;

  void setVolume(float volume);
  ma_sound_group &nativeGroup() noexcept { return m_group; }

private:
  ma_sound_group m_group{};
  bool m_initialized = false;
};

} // namespace cass::engine::detail
