module;
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <typeindex>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>

module cass.engine.graphics.animated_sprite;

import cass.engine.graphics.detail.active_renderer;
import cass.engine.graphics.renderer2d;
import cass.engine.graphics.spritesheet;
import cass.engine.graphics.text.font;

namespace cass::engine {

namespace {

struct AnimationKey {
  std::type_index type = typeid(void);
  std::uint64_t id = 0;

  friend bool operator==(const AnimationKey &, const AnimationKey &) = default;
};

struct AnimationKeyHash {
  std::size_t operator()(const AnimationKey &key) const noexcept {
    const std::size_t a = key.type.hash_code();
    const std::size_t b = std::hash<std::uint64_t>{}(key.id);
    return a ^ (b + 0x9e3779b97f4a7c15ULL + (a << 6) + (a >> 2));
  }
};

struct Frame {
  std::uint32_t cell = 0;
  double durationMs = 100.0;
};

struct Clip {
  std::vector<Frame> frames;
  double totalMs = 0.0;
  bool loop = true;
};

AnimationKey makeKey(const std::type_info &type, std::uint64_t id) {
  return AnimationKey{std::type_index(type), id};
}

} // namespace

struct AnimatedSprite::Impl {
  struct Playback {
    std::uint64_t animation = 0;
    double elapsedMs = 0.0;
    bool finished = false;
  };

  TextureHandle texture;
  SpriteSheetLayout layout = SpriteSheetLayout::Create(
    1, 1, SpriteSheetGrid{.frameWidth = 1, .frameHeight = 1}
  );
  std::vector<Clip> clips;
  std::unordered_map<AnimationKey, std::uint64_t, AnimationKeyHash> ids;
  std::optional<Playback> current;
  std::optional<Playback> outgoing;
  double transitionDurationMs = 0.0;
  double transitionElapsedMs = 0.0;

  [[nodiscard]] Frame samplePlayback(const Playback &playback) const {
    const Clip &clip = clips[playback.animation];
    if (clip.loop) {
      const double wrapped =
        clip.totalMs > 0.0 ? std::fmod(playback.elapsedMs, clip.totalMs) : 0.0;
      double remaining = wrapped;
      for (const Frame &frame : clip.frames) {
        if (remaining < frame.durationMs) {
          return frame;
        }
        remaining -= frame.durationMs;
      }
    } else if (
      playback.finished || playback.elapsedMs >= clip.totalMs
    ) {
      return clip.frames.back();
    }
    double remaining = std::max(0.0, playback.elapsedMs);
    for (const Frame &frame : clip.frames) {
      if (remaining < frame.durationMs) {
        return frame;
      }
      remaining -= frame.durationMs;
    }
    return clip.frames.back();
  }

  void advance(Playback &playback, double deltaMs) const {
    const Clip &clip = clips[playback.animation];
    playback.elapsedMs += deltaMs;
    if (clip.loop) {
      if (clip.totalMs > 0.0) {
        playback.elapsedMs = std::fmod(playback.elapsedMs, clip.totalMs);
      }
      return;
    }
    if (playback.elapsedMs >= clip.totalMs) {
      playback.elapsedMs = clip.totalMs;
      playback.finished = true;
    }
  }
};

namespace {

[[nodiscard]] SpriteSheetLayout makeLayout(
  const TextureHandle &texture, const AnimatedSpriteOptions &options
) {
  if (!texture) {
    throw std::invalid_argument("AnimatedSprite needs a loaded texture.");
  }
  const auto toU32 = [](float value, const char *name) -> std::uint32_t {
    if (!std::isfinite(value) || value < 1.0f ||
        value > static_cast<float>(std::numeric_limits<std::uint32_t>::max()) ||
        value != std::floor(value)) {
      throw std::invalid_argument(
        std::string("AnimatedSprite ") + name +
        " must be a positive whole number of pixels."
      );
    }
    return static_cast<std::uint32_t>(value);
  };
  return SpriteSheetLayout::Create(
    texture->getWidth(), texture->getHeight(),
    SpriteSheetGrid{
      .frameWidth = toU32(options.frame.x, "frame width"),
      .frameHeight = toU32(options.frame.y, "frame height"),
      .marginX = options.marginX,
      .marginY = options.marginY,
      .spacingX = options.spacingX,
      .spacingY = options.spacingY,
    }
  );
}

} // namespace

AnimatedSprite::AnimatedSprite(
  const std::filesystem::path &path, AnimatedSpriteOptions options
) {
  Texture2D texture(path, options.texture);
  const SpriteSheetLayout layout = makeLayout(texture.handle(), options);
  m_impl = std::make_unique<Impl>();
  m_impl->texture = texture.handle();
  m_impl->layout = layout;
}

AnimatedSprite::AnimatedSprite(
  Texture2D texture, AnimatedSpriteOptions options
) {
  const SpriteSheetLayout layout = makeLayout(texture.handle(), options);
  m_impl = std::make_unique<Impl>();
  m_impl->texture = texture.handle();
  m_impl->layout = layout;
}

AnimatedSprite::~AnimatedSprite() = default;
AnimatedSprite::AnimatedSprite(AnimatedSprite &&) noexcept = default;
AnimatedSprite &
AnimatedSprite::operator=(AnimatedSprite &&) noexcept = default;

void AnimatedSprite::addAnimationImpl(
  const std::type_info &type, std::uint64_t id, AnimationDesc definition
) {
  if (!m_impl) {
    throw std::logic_error("AnimatedSprite has been moved from.");
  }
  if (definition.frames.empty()) {
    throw std::invalid_argument(
      "AnimatedSprite animation needs at least one frame."
    );
  }
  if (definition.frameDuration <= std::chrono::milliseconds::zero()) {
    throw std::invalid_argument(
      "AnimatedSprite frame duration must be greater than zero."
    );
  }
  if (
    !definition.frameDurations.empty() &&
    definition.frameDurations.size() != definition.frames.size()
  ) {
    throw std::invalid_argument(
      "AnimatedSprite per-frame durations must match the frame count."
    );
  }

  Clip clip;
  clip.loop = definition.loop;
  clip.frames.reserve(definition.frames.size());
  for (std::size_t index = 0; index < definition.frames.size(); ++index) {
    const std::uint32_t cell = definition.frames[index];
    if (!m_impl->layout.containsCell(cell)) {
      throw std::out_of_range(
        "AnimatedSprite frame cell is outside its sprite sheet."
      );
    }
    const auto duration =
      definition.frameDurations.empty()
        ? definition.frameDuration
        : definition.frameDurations[index];
    if (duration <= std::chrono::milliseconds::zero()) {
      throw std::invalid_argument(
        "AnimatedSprite frame duration must be greater than zero."
      );
    }
    clip.frames.push_back(
      Frame{.cell = cell, .durationMs = static_cast<double>(duration.count())}
    );
    clip.totalMs += static_cast<double>(duration.count());
  }

  const AnimationKey key = makeKey(type, id);
  const auto existing = m_impl->ids.find(key);
  if (existing != m_impl->ids.end()) {
    m_impl->clips[existing->second] = std::move(clip);
  } else {
    const std::uint64_t index = m_impl->clips.size();
    m_impl->clips.push_back(std::move(clip));
    m_impl->ids.emplace(key, index);
  }
}

void AnimatedSprite::playImpl(
  const std::type_info &type, std::uint64_t id, std::int64_t transitionMs
) {
  if (!m_impl) {
    throw std::logic_error("AnimatedSprite has been moved from.");
  }
  const auto found = m_impl->ids.find(makeKey(type, id));
  if (found == m_impl->ids.end()) {
    throw std::out_of_range(
      "AnimatedSprite::play received an animation that was not defined."
    );
  }
  if (m_impl->current && m_impl->current->animation == found->second) {
    return;
  }

  if (m_impl->current && transitionMs > 0) {
    m_impl->outgoing = m_impl->current;
    m_impl->transitionDurationMs = static_cast<double>(transitionMs);
    m_impl->transitionElapsedMs = 0.0;
  } else {
    m_impl->outgoing.reset();
    m_impl->transitionDurationMs = 0.0;
    m_impl->transitionElapsedMs = 0.0;
  }
  m_impl->current = Impl::Playback{.animation = found->second};
}

void AnimatedSprite::update(float deltaSeconds) {
  if (!m_impl) {
    throw std::logic_error("AnimatedSprite has been moved from.");
  }
  if (!std::isfinite(deltaSeconds) || deltaSeconds < 0.0f) {
    throw std::invalid_argument(
      "AnimatedSprite::update requires finite, non-negative seconds."
    );
  }
  if (!m_impl->current) {
    return;
  }
  const double deltaMs = static_cast<double>(deltaSeconds) * 1000.0;
  if (!std::isfinite(deltaMs)) {
    throw std::invalid_argument("AnimatedSprite delta is too large.");
  }
  m_impl->advance(*m_impl->current, deltaMs);
  if (m_impl->outgoing) {
    m_impl->advance(*m_impl->outgoing, deltaMs);
    m_impl->transitionElapsedMs += deltaMs;
    if (m_impl->transitionElapsedMs >= m_impl->transitionDurationMs) {
      m_impl->outgoing.reset();
      m_impl->transitionDurationMs = 0.0;
      m_impl->transitionElapsedMs = 0.0;
    }
  }
}

bool AnimatedSprite::isPlaying() const noexcept {
  return m_impl && m_impl->current;
}

bool AnimatedSprite::isTransitioning() const noexcept {
  return m_impl && m_impl->outgoing;
}

AnimatedSpriteSample AnimatedSprite::sample() const {
  if (!m_impl || !m_impl->current) {
    throw std::logic_error(
      "AnimatedSprite::play must be called before it can be drawn."
    );
  }
  AnimatedSpriteSample sample;
  if (m_impl->outgoing) {
    const float progress = static_cast<float>(std::clamp(
      m_impl->transitionElapsedMs / m_impl->transitionDurationMs, 0.0, 1.0
    ));
    sample.layers[0] = {
      .cell = m_impl->samplePlayback(*m_impl->outgoing).cell,
      .opacity = 1.0f - progress,
    };
    sample.layers[1] = {
      .cell = m_impl->samplePlayback(*m_impl->current).cell,
      .opacity = progress,
    };
    sample.count = 2;
  } else {
    sample.layers[0] = {
      .cell = m_impl->samplePlayback(*m_impl->current).cell,
      .opacity = 1.0f,
    };
    sample.count = 1;
  }
  return sample;
}

const TextureHandle &AnimatedSprite::texture() const noexcept {
  static const TextureHandle empty;
  return m_impl ? m_impl->texture : empty;
}

const SpriteSheetLayout &AnimatedSprite::layout() const noexcept {
  static const SpriteSheetLayout empty = SpriteSheetLayout::Create(
    1, 1, SpriteSheetGrid{.frameWidth = 1, .frameHeight = 1}
  );
  return m_impl ? m_impl->layout : empty;
}

} // namespace cass::engine
