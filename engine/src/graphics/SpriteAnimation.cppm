module;
#include <cstddef>
#include <cstdint>
#include <optional>
#include <unordered_map>
#include <vector>

export module cass.engine.graphics.sprite_animation;

export import cass.engine.graphics.render;
export import cass.engine.graphics.vulkan.texture;

export namespace cass::engine {

class SpriteAnimator;

class AnimationId {
public:
  constexpr AnimationId() = default;

  constexpr bool isValid() const noexcept { return m_value != 0; }
  friend constexpr bool operator==(AnimationId, AnimationId) = default;

private:
  explicit constexpr AnimationId(uint64_t value) : m_value(value) {}

  uint64_t m_value = 0;
  friend class SpriteAnimator;
};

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

class SpriteAnimator {
public:
  SpriteAnimator(TextureHandle spritesheet, SpriteSheetGrid grid);

  AnimationId addAnimation(SpriteAnimation animation);
  void play(AnimationId animation, uint32_t transitionDurationMs = 0);
  void update(float deltaSeconds);
  void draw(const SpriteProperties &properties) const;

  AnimationId currentAnimation() const noexcept;
  uint32_t currentFrame() const noexcept;
  bool isTransitioning() const noexcept { return m_outgoing.has_value(); }

private:
  struct Playback {
    AnimationId animation;
    std::size_t frameIndex = 0;
    float elapsedMs = 0.0f;
    bool finished = false;
  };

  TextureHandle m_spritesheet;
  SpriteSheetGrid m_grid;
  uint32_t m_columns = 0;
  uint32_t m_rows = 0;
  std::unordered_map<uint64_t, SpriteAnimation> m_animations;
  std::optional<Playback> m_current;
  std::optional<Playback> m_outgoing;
  float m_transitionDurationMs = 0.0f;
  float m_transitionElapsedMs = 0.0f;

  const SpriteAnimation &animationFor(AnimationId animation) const;
  void advance(Playback &playback, float deltaMs);
  void drawPlayback(
    const Playback &playback, const SpriteProperties &properties, float opacity
  ) const;
};

} // namespace cass::engine
