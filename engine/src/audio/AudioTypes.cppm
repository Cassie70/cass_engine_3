module;
#include <cstdint>
#include <filesystem>
#include <type_traits>

export module cass.engine.audio.audio_types;

export import cass.engine.graphics.types;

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

template <auto Channel>
  requires std::is_enum_v<decltype(Channel)>
class AudioSoundHandle {
public:
  AudioSoundHandle() = default;

  explicit operator bool() const noexcept { return m_id != 0; }
  friend bool operator==(const AudioSoundHandle &, const AudioSoundHandle &) =
    default;

  /// Internal: wraps a sound id owned by AudioManager. AudioManager lives in
  /// another module, so it cannot be a friend of this class; these two members
  /// are the module-safe equivalent of the previous `friend class` access.
  static AudioSoundHandle fromId(std::uint64_t id) noexcept {
    return AudioSoundHandle(id);
  }
  std::uint64_t id() const noexcept { return m_id; }

private:
  explicit AudioSoundHandle(std::uint64_t id) : m_id(id) {}

  std::uint64_t m_id = 0;
};

} // namespace cass::engine
