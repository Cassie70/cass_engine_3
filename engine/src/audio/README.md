# Audio

The static `AudioManager` API uses the vendored miniaudio backend. It supports
WAV, MP3, and OGG Vorbis files. AAC is not supported by this integration.

`Application` initializes and shuts down the manager automatically. Define
channel values in an enum and create only the channels the game needs. The
channel type is part of each handle, preventing sounds and channels from
different enum values from being mixed:

```cpp
enum class GameAudioChannel { Effects, Music };

AudioManager::CreateChannel<GameAudioChannel::Effects>();
const auto effect = AudioManager::LoadSound<GameAudioChannel::Effects>(
  "assets/effect.wav",
  {.volume = 0.8f, .pitch = 1.0f, .looping = false}
);
AudioManager::Play(effect);
AudioManager::SetSoundVolume(effect, 0.5f);
AudioManager::SetSoundPitch(effect, 1.25f);
AudioManager::SetChannelVolume<GameAudioChannel::Effects>(0.7f);
```

Create each channel with `AudioManager::CreateChannel<EnumValue>()`; there are
no predefined channels, names, or channel handles. `LoadSound<EnumValue>` and
channel controls use the same enum value. The returned sound handle also
retains that enum value in its type, so it cannot be passed to another
channel-specific sound handle.

By default, mono sounds are spatialized in 3D and stereo sounds play in 2D.
Set the listener with `AudioManager::SetListenerPosition`; position individual
spatialized sounds with `AudioManager::SetSoundPosition`. Requesting 3D
spatialization for a stereo file throws `std::invalid_argument`.

Volume is linear (1.0 is the original level; values above 1.0 amplify). Pitch
changes playback speed and pitch together. Set `streaming = true` in
`AudioSoundOptions` for long files that should stream instead of being decoded
fully. `AudioManager::Play` restarts a sound from the beginning, and each
loaded sound handle represents one playback instance.
