module;
#include <miniaudio/miniaudio.h>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <format>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <typeindex>
#include <typeinfo>
#include <unordered_map>
#include <utility>

module cass.engine.audio.audio_manager;

import cass.engine.audio.detail.audio_channel;
import cass.engine.audio.detail.audio_sound;

namespace cass::engine {
namespace {

std::atomic<std::uint64_t> s_nextHandleId{1};

std::uint64_t nextHandleId() {
  const std::uint64_t id =
    s_nextHandleId.fetch_add(1, std::memory_order_relaxed);
  if (id == 0) {
    throw std::overflow_error("Audio handle ID space exhausted.");
  }
  return id;
}

void validateVolume(float volume, const char *description) {
  if (!std::isfinite(volume) || volume < 0.0f) {
    throw std::invalid_argument(
      std::format("{} volume must be finite and non-negative.", description)
    );
  }
}

void validatePitch(float pitch) {
  if (!std::isfinite(pitch) || pitch <= 0.0f) {
    throw std::invalid_argument(
      "Sound pitch must be finite and greater than zero."
    );
  }
}

void throwAudioError(const char *operation, ma_result result) {
  throw std::runtime_error(std::format(
    "{}: {}.", operation, ma_result_description(result)
  ));
}

struct AudioChannelKey {
  std::type_index type;
  std::uint64_t value;

  friend bool operator==(const AudioChannelKey &, const AudioChannelKey &) =
    default;
};

struct AudioChannelKeyHash {
  std::size_t operator()(const AudioChannelKey &key) const noexcept {
    const auto typeHash = std::hash<std::type_index>{}(key.type);
    const auto valueHash = std::hash<std::uint64_t>{}(key.value);
    return typeHash ^ (valueHash << 1);
  }
};

class AudioManagerState {
public:
  ma_engine engine{};
  bool engineInitialized = false;

  explicit AudioManagerState(float masterVolume) {
    ma_result result = ma_engine_init(nullptr, &engine);
    if (result != MA_SUCCESS) {
      throwAudioError("Failed to initialize audio manager", result);
    }
    engineInitialized = true;

    result = ma_engine_set_volume(&engine, masterVolume);
    if (result != MA_SUCCESS) {
      ma_engine_uninit(&engine);
      engineInitialized = false;
      throwAudioError("Failed to set master volume", result);
    }
  }

  ~AudioManagerState() {
    m_sounds.clear();
    m_channels.clear();
    if (engineInitialized) {
      ma_engine_uninit(&engine);
    }
  }

  void createChannel(const AudioChannelKey &key, float volume) {
    if (m_channelsByKey.contains(key)) {
      throw std::logic_error("Audio channel enum value is already registered.");
    }

    const std::uint64_t id = nextHandleId();
    auto channel = std::make_unique<detail::AudioChannel>(engine, volume);
    m_channels.emplace(id, std::move(channel));
    m_channelsByKey.emplace(key, id);
  }

  std::uint64_t loadSound(
    const std::filesystem::path &path, const AudioChannelKey &key,
    const AudioSoundOptions &options
  ) {
    validateVolume(options.volume, "Sound");
    validatePitch(options.pitch);

    detail::AudioChannel &channel = getChannel(key);
    auto sound = std::make_unique<detail::AudioSound>(
      engine, channel.nativeGroup(), path, options
    );
    const std::uint64_t id = nextHandleId();
    m_sounds.emplace(id, std::move(sound));
    return id;
  }

  detail::AudioChannel &getChannel(const AudioChannelKey &key) {
    const auto channelId = m_channelsByKey.find(key);
    if (channelId == m_channelsByKey.end()) {
      throw std::out_of_range("Audio channel has not been created.");
    }
    return getChannel(channelId->second);
  }

  detail::AudioChannel &getChannel(std::uint64_t id) {
    const auto channel = m_channels.find(id);
    if (id == 0 || channel == m_channels.end()) {
      throw std::out_of_range("Audio channel handle is invalid.");
    }
    return *channel->second;
  }

  detail::AudioSound &getSound(std::uint64_t id) {
    const auto sound = m_sounds.find(id);
    if (id == 0 || sound == m_sounds.end()) {
      throw std::out_of_range("Audio sound handle is invalid.");
    }
    return *sound->second;
  }

  bool unloadSound(std::uint64_t id) { return m_sounds.erase(id) != 0; }

private:
  std::unordered_map<
    std::uint64_t, std::unique_ptr<detail::AudioChannel>
  > m_channels;
  std::unordered_map<AudioChannelKey, std::uint64_t, AudioChannelKeyHash>
    m_channelsByKey;
  std::unordered_map<std::uint64_t, std::unique_ptr<detail::AudioSound>>
    m_sounds;
};

std::unique_ptr<AudioManagerState> s_state;

AudioManagerState &active() {
  if (!s_state) {
    throw std::logic_error("AudioManager is not initialized.");
  }
  return *s_state;
}

} // namespace

void AudioManager::Initialize(const AudioManagerConfig &config) {
  if (s_state) {
    throw std::logic_error("AudioManager is already initialized.");
  }
  validateVolume(config.masterVolume, "Master");
  s_state = std::make_unique<AudioManagerState>(config.masterVolume);
}

void AudioManager::Shutdown() noexcept { s_state.reset(); }

bool AudioManager::IsInitialized() noexcept { return static_cast<bool>(s_state); }

void AudioManager::CreateChannelImpl(
  std::type_index channelType, std::uint64_t channelValue, float volume
) {
  validateVolume(volume, "Audio channel");
  active().createChannel({channelType, channelValue}, volume);
}

std::uint64_t AudioManager::LoadSoundImpl(
  const std::filesystem::path &path, std::type_index channelType,
  std::uint64_t channelValue, const AudioSoundOptions &options
) {
  return active().loadSound(path, {channelType, channelValue}, options);
}

void AudioManager::UnloadSoundImpl(std::uint64_t sound) {
  if (!active().unloadSound(sound)) {
    throw std::out_of_range("Audio sound handle is invalid.");
  }
}

void AudioManager::PlayImpl(std::uint64_t sound) {
  active().getSound(sound).play();
}

void AudioManager::StopImpl(std::uint64_t sound) {
  active().getSound(sound).stop();
}

void AudioManager::RewindImpl(std::uint64_t sound) {
  active().getSound(sound).rewind();
}

bool AudioManager::IsPlayingImpl(std::uint64_t sound) {
  return active().getSound(sound).isPlaying();
}

bool AudioManager::IsSpatializedImpl(std::uint64_t sound) {
  return active().getSound(sound).isSpatialized();
}

void AudioManager::SetSoundVolumeImpl(std::uint64_t sound, float volume) {
  active().getSound(sound).setVolume(volume);
}

void AudioManager::SetSoundPitchImpl(std::uint64_t sound, float pitch) {
  active().getSound(sound).setPitch(pitch);
}

void AudioManager::SetSoundLoopingImpl(std::uint64_t sound, bool looping) {
  active().getSound(sound).setLooping(looping);
}

void AudioManager::SetSoundPositionImpl(
  std::uint64_t sound, const Vec3 &position
) {
  active().getSound(sound).setPosition(position);
}

void AudioManager::SetMasterVolume(float volume) {
  validateVolume(volume, "Master");
  const ma_result result = ma_engine_set_volume(&active().engine, volume);
  if (result != MA_SUCCESS) {
    throwAudioError("Failed to set master volume", result);
  }
}

void AudioManager::SetChannelVolumeImpl(
  std::type_index channelType, std::uint64_t channelValue, float volume
) {
  active()
    .getChannel({channelType, channelValue})
    .setVolume(volume);
}

void AudioManager::SetListenerPosition(const Vec3 &position) {
  ma_engine_listener_set_position(
    &active().engine, 0, position.x, position.y, position.z
  );
}

void AudioManager::SetListenerDirection(const Vec3 &direction) {
  ma_engine_listener_set_direction(
    &active().engine, 0, direction.x, direction.y, direction.z
  );
}

} // namespace cass::engine
