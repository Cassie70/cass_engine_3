export module cass.engine.audio.audio_types;

export namespace cass::engine {

enum class AudioSpatialization {
  Auto,
  Disabled,
  Enabled,
};

struct AudioManagerConfig {
  float masterVolume = 1.0f;
};

struct AudioSoundOptions {
  float volume = 1.0f;
  float pitch = 1.0f;
  bool looping = false;
  bool streaming = false;
  AudioSpatialization spatialization = AudioSpatialization::Auto;
};

} // namespace cass::engine
