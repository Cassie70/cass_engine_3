module;
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <stdexcept>
#include <unordered_map>
#include <utility>
#include <vector>

module cass.engine.graphics.sprite_animation;

namespace cass::engine {

namespace {

std::atomic<uint64_t> s_nextAnimationId{1};

uint64_t allocateAnimationId() {
  uint64_t value = s_nextAnimationId.load(std::memory_order_relaxed);
  while (true) {
    if (value == std::numeric_limits<uint64_t>::max()) {
      throw std::overflow_error("AnimationId space exhausted.");
    }
    if (
      s_nextAnimationId.compare_exchange_weak(
        value, value + 1, std::memory_order_relaxed
      )
    ) {
      return value;
    }
  }
}

} // namespace

SpriteAnimator::SpriteAnimator(TextureHandle spritesheet, SpriteSheetGrid grid)
    : m_spritesheet(std::move(spritesheet)) {
  if (!m_spritesheet) {
    throw std::invalid_argument(
      "SpriteAnimator requires a spritesheet texture."
    );
  }
  if (grid.frameWidth == 0 || grid.frameHeight == 0) {
    throw std::invalid_argument(
      "SpriteSheetGrid frame dimensions must be non-zero."
    );
  }

  const uint64_t textureWidth = m_spritesheet->getWidth();
  const uint64_t textureHeight = m_spritesheet->getHeight();
  if (
    2ULL * grid.marginX + grid.frameWidth > textureWidth ||
    2ULL * grid.marginY + grid.frameHeight > textureHeight
  ) {
    throw std::invalid_argument(
      "SpriteSheetGrid margins leave no complete frame in the texture."
    );
  }

  const uint64_t innerWidth = textureWidth - 2ULL * grid.marginX;
  const uint64_t innerHeight = textureHeight - 2ULL * grid.marginY;
  m_columns = static_cast<uint32_t>(
    (innerWidth + grid.spacingX) /
    (static_cast<uint64_t>(grid.frameWidth) + grid.spacingX)
  );
  m_rows = static_cast<uint32_t>(
    (innerHeight + grid.spacingY) /
    (static_cast<uint64_t>(grid.frameHeight) + grid.spacingY)
  );
  m_grid = grid;
}

AnimationId SpriteAnimator::addAnimation(SpriteAnimation animation) {
  if (animation.frames.empty()) {
    throw std::invalid_argument(
      "SpriteAnimator animation requires at least one frame."
    );
  }

  for (const auto &frame : animation.frames) {
    if (frame.durationMs == 0) {
      throw std::invalid_argument(
        "SpriteAnimator frame duration must be greater than zero."
      );
    }
    if (
      static_cast<uint64_t>(frame.index) >=
      static_cast<uint64_t>(m_columns) * m_rows
    ) {
      throw std::out_of_range(
        "SpriteAnimator frame index is outside the sprite sheet grid."
      );
    }
  }

  const uint64_t id = allocateAnimationId();
  if (!m_animations.emplace(id, std::move(animation)).second) {
    throw std::logic_error("Failed to register a unique animation ID.");
  }
  return AnimationId(id);
}

void SpriteAnimator::play(
  AnimationId animation, uint32_t transitionDurationMs
) {
  const auto found = m_animations.find(animation.m_value);
  if (found == m_animations.end()) {
    throw std::out_of_range("SpriteAnimator received an unknown AnimationId.");
  }
  if (m_current && m_current->animation == animation) {
    return;
  }

  if (m_current && transitionDurationMs > 0) {
    m_outgoing = std::move(m_current);
    m_transitionDurationMs = static_cast<float>(transitionDurationMs);
    m_transitionElapsedMs = 0.0f;
  } else {
    m_outgoing.reset();
    m_transitionDurationMs = 0.0f;
    m_transitionElapsedMs = 0.0f;
  }
  m_current = Playback{.animation = animation};
}

void SpriteAnimator::update(float deltaSeconds) {
  if (!std::isfinite(deltaSeconds) || deltaSeconds < 0.0f) {
    throw std::invalid_argument(
      "SpriteAnimator::update requires a finite, non-negative delta time."
    );
  }
  if (!m_current) {
    return;
  }

  const float deltaMs = deltaSeconds * 1000.0f;
  if (!std::isfinite(deltaMs)) {
    throw std::invalid_argument("SpriteAnimator delta time is too large.");
  }
  advance(*m_current, deltaMs);
  if (m_outgoing) {
    advance(*m_outgoing, deltaMs);
    m_transitionElapsedMs += deltaMs;
    if (m_transitionElapsedMs >= m_transitionDurationMs) {
      m_outgoing.reset();
      m_transitionDurationMs = 0.0f;
      m_transitionElapsedMs = 0.0f;
    }
  }
}

void SpriteAnimator::draw(const SpriteProperties &properties) const {
  if (!m_current) {
    throw std::logic_error("SpriteAnimator::play must be called before draw.");
  }
  if (m_outgoing) {
    const float progress =
      std::clamp(m_transitionElapsedMs / m_transitionDurationMs, 0.0f, 1.0f);
    drawPlayback(*m_outgoing, properties, 1.0f - progress);
    drawPlayback(*m_current, properties, progress);
  } else {
    drawPlayback(*m_current, properties, 1.0f);
  }
}

AnimationId SpriteAnimator::currentAnimation() const noexcept {
  return m_current ? m_current->animation : AnimationId{};
}

uint32_t SpriteAnimator::currentFrame() const noexcept {
  return m_current ? static_cast<uint32_t>(m_current->frameIndex) : 0;
}

const SpriteAnimation &
SpriteAnimator::animationFor(AnimationId animation) const {
  const auto found = m_animations.find(animation.m_value);
  if (found == m_animations.end()) {
    throw std::out_of_range("SpriteAnimator received an unknown AnimationId.");
  }
  return found->second;
}

void SpriteAnimator::advance(Playback &playback, float deltaMs) {
  const auto &animation = animationFor(playback.animation);
  if (playback.finished) {
    return;
  }

  double positionMs = playback.elapsedMs + static_cast<double>(deltaMs);
  double totalDurationMs = 0.0;
  for (const auto &frame : animation.frames) {
    totalDurationMs += frame.durationMs;
  }
  for (std::size_t i = 0; i < playback.frameIndex; ++i) {
    positionMs += animation.frames[i].durationMs;
  }

  if (animation.loop) {
    positionMs = std::fmod(positionMs, totalDurationMs);
  } else if (positionMs >= totalDurationMs) {
    playback.frameIndex = animation.frames.size() - 1;
    playback.elapsedMs = 0.0f;
    playback.finished = true;
    return;
  }

  playback.frameIndex = 0;
  while (positionMs >= animation.frames[playback.frameIndex].durationMs) {
    positionMs -= animation.frames[playback.frameIndex].durationMs;
    ++playback.frameIndex;
  }
  playback.elapsedMs = static_cast<float>(positionMs);
}

void SpriteAnimator::drawPlayback(
  const Playback &playback, const SpriteProperties &properties, float opacity
) const {
  if (opacity <= 0.0f) {
    return;
  }
  const auto &frame =
    animationFor(playback.animation).frames[playback.frameIndex];
  const uint32_t column = frame.index % m_columns;
  const uint32_t row = frame.index / m_columns;
  const float x = static_cast<float>(
    m_grid.marginX +
    static_cast<uint64_t>(column) *
      (static_cast<uint64_t>(m_grid.frameWidth) + m_grid.spacingX)
  );
  const float y = static_cast<float>(
    m_grid.marginY +
    static_cast<uint64_t>(row) *
      (static_cast<uint64_t>(m_grid.frameHeight) + m_grid.spacingY)
  );
  SpriteProperties sprite = properties;
  sprite.texture = m_spritesheet;
  sprite.uv = UVRect::FromPixels(
    x, y, static_cast<float>(m_grid.frameWidth),
    static_cast<float>(m_grid.frameHeight),
    static_cast<float>(m_spritesheet->getWidth()),
    static_cast<float>(m_spritesheet->getHeight())
  );
  const uint32_t alpha = sprite.color & 0xFF;
  sprite.color =
    (sprite.color & 0xFFFFFF00) |
    static_cast<uint32_t>(std::lround(static_cast<float>(alpha) * opacity));
  Render::Sprite(sprite);
}

} // namespace cass::engine
