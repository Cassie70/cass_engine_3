module;
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

export module cass.engine.graphics.sprite_animation;

export import cass.engine.graphics.drawables;
export import cass.engine.graphics.vulkan.texture;

export namespace cass::engine {

struct SpriteAnimationFrame {
  uint32_t index = 0;
  uint32_t durationMs = 100;
};

struct SpriteSheetGrid {
  uint32_t frameWidth = 0;
  uint32_t frameHeight = 0;
  uint32_t marginX = 0;
  uint32_t marginY = 0;
  uint32_t spacingX = 0;
  uint32_t spacingY = 0;
};

struct SpriteAnimation {
  std::vector<SpriteAnimationFrame> frames;
  bool loop = true;
};

/// Sprites to draw for one animation state: exactly one, or two while a
/// cross-fade between animations is in progress.
///
/// The animator does not draw; it hands back the sprites of the current state.
/// `Render::AnimatedSprite` takes the frame, so drawing is a single call:
///
/// ```cpp
/// Render::AnimatedSprite(animator.frame(base));
/// ```
///
/// Iterating stays available when the sprites need a different target:
///
/// ```cpp
/// for (const SpriteProperties &sprite : animator.frame(base)) { ... }
/// ```
class SpriteFrame {
public:
  using const_iterator = const SpriteProperties *;

  SpriteFrame() = default;

  explicit SpriteFrame(const SpriteProperties &sprite)
      : m_sprites{sprite}, m_count(1) {}

  SpriteFrame(
    const SpriteProperties &outgoing, const SpriteProperties &incoming
  )
      : m_sprites{outgoing, incoming}, m_count(2) {}

  [[nodiscard]] const_iterator begin() const noexcept {
    return m_sprites.data();
  }
  [[nodiscard]] const_iterator end() const noexcept {
    return m_sprites.data() + m_count;
  }
  [[nodiscard]] std::size_t size() const noexcept { return m_count; }
  [[nodiscard]] bool empty() const noexcept { return m_count == 0; }

private:
  std::array<SpriteProperties, 2> m_sprites{};
  std::size_t m_count = 0;
};

/// `Animations` debe ser un enum que nombre las animaciones del animador.
template <typename Animations>
concept SpriteAnimationSet = std::is_enum_v<Animations>;

namespace detail {

inline void
validateGrid(const TextureHandle &spritesheet, const SpriteSheetGrid &grid) {
  if (!spritesheet) {
    throw std::invalid_argument(
      "SpriteAnimator requires a spritesheet texture."
    );
  }
  if (grid.frameWidth == 0 || grid.frameHeight == 0) {
    throw std::invalid_argument(
      "SpriteSheetGrid frame dimensions must be non-zero."
    );
  }

  const uint64_t textureWidth = spritesheet->getWidth();
  const uint64_t textureHeight = spritesheet->getHeight();
  if (
    2ULL * grid.marginX + grid.frameWidth > textureWidth ||
    2ULL * grid.marginY + grid.frameHeight > textureHeight
  ) {
    throw std::invalid_argument(
      "SpriteSheetGrid margins leave no complete frame in the texture."
    );
  }
}

inline uint32_t
computeColumns(const TextureHandle &spritesheet, const SpriteSheetGrid &grid) {
  const uint64_t innerWidth = spritesheet->getWidth() - 2ULL * grid.marginX;
  return static_cast<uint32_t>(
    (innerWidth + grid.spacingX) /
    (static_cast<uint64_t>(grid.frameWidth) + grid.spacingX)
  );
}

inline uint32_t
computeRows(const TextureHandle &spritesheet, const SpriteSheetGrid &grid) {
  const uint64_t innerHeight = spritesheet->getHeight() - 2ULL * grid.marginY;
  return static_cast<uint32_t>(
    (innerHeight + grid.spacingY) /
    (static_cast<uint64_t>(grid.frameHeight) + grid.spacingY)
  );
}

} // namespace detail

/// Animador cuyas animaciones son exactamente los valores del enum
/// `Animations`, igual que los canales de audio de `AudioManager`.
///
/// ```cpp
/// enum class DiablitoAnimation { IdleFront, IdleRight, WalkFront, WalkUp };
///
/// SpriteAnimator<DiablitoAnimation> animator(spritesheet, {
///   .frameWidth = 16,
///   .frameHeight = 16,
///   .spacingX = 1,
///   .spacingY = 1,
/// });
/// animator.addAnimation(DiablitoAnimation::WalkFront, {
///   .frames = {{2, 100}, {3, 100}},
/// });
/// animator.play(DiablitoAnimation::WalkFront);
///
/// // El animador no dibuja: entrega los sprites del estado actual.
/// Render::AnimatedSprite(animator.frame(base));
/// ```
template <SpriteAnimationSet Animations> class SpriteAnimator {
public:
  using Animation = Animations;

  SpriteAnimator(TextureHandle spritesheet, SpriteSheetGrid grid)
      : m_spritesheet(std::move(spritesheet)), m_grid(grid) {
    detail::validateGrid(m_spritesheet, m_grid);
    m_columns = detail::computeColumns(m_spritesheet, m_grid);
    m_rows = detail::computeRows(m_spritesheet, m_grid);
  }

  SpriteAnimator(const SpriteAnimator &) = delete;
  SpriteAnimator &operator=(const SpriteAnimator &) = delete;
  SpriteAnimator(SpriteAnimator &&) noexcept = default;
  SpriteAnimator &operator=(SpriteAnimator &&) noexcept = default;
  ~SpriteAnimator() = default;

  /// Registra (o reemplaza) los frames de una animación concreta del enum.
  void addAnimation(Animations animation, SpriteAnimation definition) {
    if (definition.frames.empty()) {
      throw std::invalid_argument(
        "SpriteAnimator animation requires at least one frame."
      );
    }

    for (const auto &frame : definition.frames) {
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

    const std::size_t index = indexOf(animation);
    if (index >= m_animations.size()) {
      m_animations.resize(index + 1);
    }
    m_animations[index] = std::move(definition);
  }

  /// Reproduce una animación del enum con un fundido opcional en ms.
  void play(Animations animation, uint32_t transitionDurationMs = 0) {
    const std::size_t index = indexOf(animation);
    if (index >= m_animations.size() || !m_animations[index]) {
      throw std::out_of_range(
        "SpriteAnimator::play received an undefined animation."
      );
    }
    if (m_current && m_current->animation == index) {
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
    m_current = Playback{.animation = index};
  }

  void update(float deltaSeconds) {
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

  /// Sprites for the current animation state, using `properties` as the
  /// template for transform, tint and layer. Returns two sprites while a
  /// cross-fade is running.
  [[nodiscard]] SpriteFrame
  frame(const SpriteProperties &properties = {}) const {
    if (!m_current) {
      throw std::logic_error(
        "SpriteAnimator::play must be called before frame()."
      );
    }
    if (m_outgoing) {
      const float progress =
        std::clamp(m_transitionElapsedMs / m_transitionDurationMs, 0.0f, 1.0f);
      return SpriteFrame(
        makeSprite(*m_outgoing, properties, 1.0f - progress),
        makeSprite(*m_current, properties, progress)
      );
    }
    return SpriteFrame(makeSprite(*m_current, properties, 1.0f));
  }

  std::optional<Animations> currentAnimation() const noexcept {
    if (!m_current) {
      return std::nullopt;
    }
    return static_cast<Animations>(m_current->animation);
  }

  uint32_t currentFrame() const noexcept {
    return m_current ? static_cast<uint32_t>(m_current->frameIndex) : 0;
  }

  bool isTransitioning() const noexcept { return m_outgoing.has_value(); }

private:
  struct Playback {
    std::size_t animation = 0;
    std::size_t frameIndex = 0;
    float elapsedMs = 0.0f;
    bool finished = false;
  };

  static constexpr std::size_t indexOf(Animations animation) noexcept {
    return static_cast<std::size_t>(
      static_cast<std::underlying_type_t<Animations>>(animation)
    );
  }

  const SpriteAnimation &animationFor(std::size_t animation) const {
    if (animation >= m_animations.size() || !m_animations[animation]) {
      throw std::out_of_range(
        "SpriteAnimator received an animation that is not defined."
      );
    }
    return *m_animations[animation];
  }

  void advance(Playback &playback, float deltaMs) {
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

  SpriteProperties makeSprite(
    const Playback &playback, const SpriteProperties &properties, float opacity
  ) const {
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
    return sprite;
  }

  TextureHandle m_spritesheet;
  SpriteSheetGrid m_grid;
  uint32_t m_columns = 0;
  uint32_t m_rows = 0;
  std::vector<std::optional<SpriteAnimation>> m_animations;
  std::optional<Playback> m_current;
  std::optional<Playback> m_outgoing;
  float m_transitionDurationMs = 0.0f;
  float m_transitionElapsedMs = 0.0f;
};

} // namespace cass::engine
