#pragma once

#include "graphics/Types.hpp"
#include <cstdint>
#include <filesystem>
#include <type_traits>

namespace cass::engine {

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

class AudioManager;

template <auto Channel>
  requires std::is_enum_v<decltype(Channel)>
class AudioSoundHandle {
public:
  AudioSoundHandle() = default;

  explicit operator bool() const noexcept { return m_id != 0; }
  friend bool operator==(const AudioSoundHandle &, const AudioSoundHandle &) =
    default;

private:
  explicit AudioSoundHandle(std::uint64_t id) : m_id(id) {}

  std::uint64_t m_id = 0;

  friend class AudioManager;
};

} // namespace cass::engine
