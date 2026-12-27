module;
#include <cstdint>
#include <filesystem>
#include <type_traits>
#include <typeindex>

export module cass.engine.audio.audio_manager;

export import cass.engine.audio.audio_types;
export import cass.engine.graphics.types;

export namespace cass::engine {

/// Typed handle to a sound loaded on a specific channel. The channel is part of
/// the type, so a sound from one channel cannot be passed to another.
///
/// Handles are created by `AudioManager` only. A handle never outlives the
/// manager: using one after `AudioManager::Shutdown()` throws instead of
/// reaching a dangling engine.
template <auto Channel>
  requires std::is_enum_v<decltype(Channel)>
class AudioSoundHandle {
public:
  AudioSoundHandle() = default;

  explicit operator bool() const noexcept { return m_id != 0; }
  friend bool
  operator==(const AudioSoundHandle &, const AudioSoundHandle &) = default;

  std::uint64_t id() const noexcept { return m_id; }

private:
  friend class AudioManager;

  explicit AudioSoundHandle(std::uint64_t id) : m_id(id) {}

  static AudioSoundHandle fromId(std::uint64_t id) noexcept {
    return AudioSoundHandle(id);
  }

  std::uint64_t m_id = 0;
};

class AudioManager {
public:
  static void Initialize(const AudioManagerConfig &config = {});
  static void Shutdown() noexcept;
  static bool IsInitialized() noexcept;

  template <auto Channel>
    requires std::is_enum_v<decltype(Channel)>
  static void CreateChannel(float initialVolume = 1.0f) {
    using ChannelEnum = decltype(Channel);
    const auto enumValue = static_cast<std::uint64_t>(
      static_cast<std::underlying_type_t<ChannelEnum>>(Channel)
    );
    CreateChannelImpl(
      std::type_index(typeid(ChannelEnum)), enumValue, initialVolume
    );
  }

  template <auto Channel>
    requires std::is_enum_v<decltype(Channel)>
  static AudioSoundHandle<Channel> LoadSound(
    const std::filesystem::path &path, const AudioSoundOptions &options = {}
  ) {
    using ChannelEnum = decltype(Channel);
    const auto enumValue = static_cast<std::uint64_t>(
      static_cast<std::underlying_type_t<ChannelEnum>>(Channel)
    );
    return AudioSoundHandle<Channel>::fromId(LoadSoundImpl(
      path, std::type_index(typeid(ChannelEnum)), enumValue, options
    ));
  }

  template <auto Channel>
    requires std::is_enum_v<decltype(Channel)>
  static void UnloadSound(AudioSoundHandle<Channel> sound) {
    UnloadSoundImpl(sound.id());
  }

  template <auto Channel>
    requires std::is_enum_v<decltype(Channel)>
  static void Play(AudioSoundHandle<Channel> sound) {
    PlayImpl(sound.id());
  }

  template <auto Channel>
    requires std::is_enum_v<decltype(Channel)>
  static void Stop(AudioSoundHandle<Channel> sound) {
    StopImpl(sound.id());
  }

  template <auto Channel>
    requires std::is_enum_v<decltype(Channel)>
  static void Rewind(AudioSoundHandle<Channel> sound) {
    RewindImpl(sound.id());
  }

  template <auto Channel>
    requires std::is_enum_v<decltype(Channel)>
  static bool IsPlaying(AudioSoundHandle<Channel> sound) {
    return IsPlayingImpl(sound.id());
  }

  template <auto Channel>
    requires std::is_enum_v<decltype(Channel)>
  static bool IsSpatialized(AudioSoundHandle<Channel> sound) {
    return IsSpatializedImpl(sound.id());
  }

  template <auto Channel>
    requires std::is_enum_v<decltype(Channel)>
  static void SetSoundVolume(AudioSoundHandle<Channel> sound, float volume) {
    SetSoundVolumeImpl(sound.id(), volume);
  }

  template <auto Channel>
    requires std::is_enum_v<decltype(Channel)>
  static void SetSoundPitch(AudioSoundHandle<Channel> sound, float pitch) {
    SetSoundPitchImpl(sound.id(), pitch);
  }

  template <auto Channel>
    requires std::is_enum_v<decltype(Channel)>
  static void SetSoundLooping(AudioSoundHandle<Channel> sound, bool looping) {
    SetSoundLoopingImpl(sound.id(), looping);
  }

  template <auto Channel>
    requires std::is_enum_v<decltype(Channel)>
  static void
  SetSoundPosition(AudioSoundHandle<Channel> sound, const Vector3<float> &position) {
    SetSoundPositionImpl(sound.id(), position);
  }

  static void SetMasterVolume(float volume);

  template <auto Channel>
    requires std::is_enum_v<decltype(Channel)>
  static void SetChannelVolume(float volume) {
    using ChannelEnum = decltype(Channel);
    const auto enumValue = static_cast<std::uint64_t>(
      static_cast<std::underlying_type_t<ChannelEnum>>(Channel)
    );
    SetChannelVolumeImpl(
      std::type_index(typeid(ChannelEnum)), enumValue, volume
    );
  }

  static void SetListenerPosition(const Vector3<float> &position);
  static void SetListenerDirection(const Vector3<float> &direction);

private:
  static void CreateChannelImpl(
    std::type_index channelType, std::uint64_t channelValue, float volume
  );
  static std::uint64_t LoadSoundImpl(
    const std::filesystem::path &path, std::type_index channelType,
    std::uint64_t channelValue, const AudioSoundOptions &options
  );
  static void UnloadSoundImpl(std::uint64_t sound);
  static void PlayImpl(std::uint64_t sound);
  static void StopImpl(std::uint64_t sound);
  static void RewindImpl(std::uint64_t sound);
  static bool IsPlayingImpl(std::uint64_t sound);
  static bool IsSpatializedImpl(std::uint64_t sound);
  static void SetSoundVolumeImpl(std::uint64_t sound, float volume);
  static void SetSoundPitchImpl(std::uint64_t sound, float pitch);
  static void SetSoundLoopingImpl(std::uint64_t sound, bool looping);
  static void SetSoundPositionImpl(std::uint64_t sound, const Vector3<float> &position);
  static void SetChannelVolumeImpl(
    std::type_index channelType, std::uint64_t channelValue, float volume
  );
};

} // namespace cass::engine
