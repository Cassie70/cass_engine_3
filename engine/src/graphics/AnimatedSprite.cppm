module;
#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>

export module cass.engine.graphics.animated_sprite;

export import cass.engine.graphics.resources;
export import cass.engine.graphics.spritesheet;
export import cass.engine.graphics.vulkan.texture;

export namespace cass::engine {

struct AnimationDesc {
  /// Row-major cells in the sprite sheet, in playback order.
  std::vector<std::uint32_t> frames;
  /// Duration of every frame unless `frameDurations` overrides it.
  std::chrono::milliseconds frameDuration{100};
  bool loop = true;
  /// Optional per-frame durations. Empty means use `frameDuration`.
  std::vector<std::chrono::milliseconds> frameDurations;
};

struct AnimatedSpriteOptions {
  Vec2 frame{16.0f, 16.0f};
  std::uint32_t marginX = 0;
  std::uint32_t marginY = 0;
  std::uint32_t spacingX = 0;
  std::uint32_t spacingY = 0;
  TextureOptions texture;
};

struct AnimatedSpriteSample {
  struct Layer {
    std::uint32_t cell = 0;
    float opacity = 1.0f;
  };

  std::array<Layer, 2> layers{};
  std::uint8_t count = 0;
};

/// Owns an animation sheet and its playback state. Drawing is deliberately
/// separate: call `Render::AnimatedSprite(*this, position, options)`.
class AnimatedSprite {
public:
  explicit AnimatedSprite(
    const std::filesystem::path &path, AnimatedSpriteOptions options = {}
  );
  explicit AnimatedSprite(
    Texture2D texture, AnimatedSpriteOptions options = {}
  );
  ~AnimatedSprite();

  AnimatedSprite(const AnimatedSprite &) = delete;
  AnimatedSprite &operator=(const AnimatedSprite &) = delete;
  AnimatedSprite(AnimatedSprite &&) noexcept;
  AnimatedSprite &operator=(AnimatedSprite &&) noexcept;

  template <typename Animation>
    requires std::is_enum_v<Animation>
  void addAnimation(Animation animation, AnimationDesc definition) {
    using Underlying = std::underlying_type_t<Animation>;
    const Underlying raw = static_cast<Underlying>(animation);
    if constexpr (std::is_signed_v<Underlying>) {
      if (raw < 0) {
        throw std::out_of_range(
          "AnimatedSprite animation id must be non-negative."
        );
      }
    }
    addAnimationImpl(
      typeid(Animation), static_cast<std::uint64_t>(raw), std::move(definition)
    );
  }

  template <typename Animation>
    requires std::is_enum_v<Animation>
  void play(
    Animation animation, std::chrono::milliseconds transition = {}
  ) {
    using Underlying = std::underlying_type_t<Animation>;
    const Underlying raw = static_cast<Underlying>(animation);
    if constexpr (std::is_signed_v<Underlying>) {
      if (raw < 0) {
        throw std::out_of_range(
          "AnimatedSprite animation id must be non-negative."
        );
      }
    }
    if (transition < std::chrono::milliseconds::zero()) {
      throw std::invalid_argument(
        "AnimatedSprite transition duration cannot be negative."
      );
    }
    playImpl(
      typeid(Animation), static_cast<std::uint64_t>(raw), transition.count()
    );
  }

  /// Advances playback; accepts finite seconds.
  void update(float deltaSeconds);

  [[nodiscard]] bool isPlaying() const noexcept;
  [[nodiscard]] bool isTransitioning() const noexcept;
  [[nodiscard]] AnimatedSpriteSample sample() const;

  /// Low-level sheet data used by `Render::AnimatedSprite`.
  [[nodiscard]] const TextureHandle &texture() const noexcept;
  [[nodiscard]] const SpriteSheetLayout &layout() const noexcept;

private:
  struct Impl;
  std::unique_ptr<Impl> m_impl;

  void addAnimationImpl(
    const std::type_info &type, std::uint64_t id, AnimationDesc definition
  );
  void playImpl(const std::type_info &type, std::uint64_t id, std::int64_t ms);
};

} // namespace cass::engine
