module;
#include <cstdint>
#include <string_view>
#include <utility>

export module cass.engine.graphics.render;

export import cass.engine.graphics.animated_sprite;
export import cass.engine.graphics.camera2d;
export import cass.engine.graphics.drawables;
export import cass.engine.graphics.text.font;
export import cass.engine.graphics.types;
export import cass.engine.physics;

export namespace cass::engine {

/// Appearance for the render-side physics diagnostic overlay.
struct PhysicsDebugDraw {
  float lineWidth = 1.5f;
  uint32_t dynamicColor = 0x55E6A5FF;
  uint32_t staticColor = 0x9BA8B8FF;
  uint32_t sleepingColor = 0x667080FF;
  float layer = 1000.0f;
};

struct AnimatedSpriteDrawOptions {
  /// World-pixel size. Zero selects the sheet's native frame size.
  Vector2<float> size{0.0f, 0.0f};
  bool flipX = false;
  bool flipY = false;
  /// Where `position` sits inside the sprite. The default is the bottom
  /// centre, i.e. the character's feet.
  Vector2<float> anchor{0.5f, 1.0f};
  float layer = 0.0f;
  uint32_t color = 0xFFFFFFFF;
  float rotation = 0.0f;
};

/// Immediate drawing facade for the current Application frame. World and clip
/// scopes restore their previous state even when a callback throws.
class Render {
public:
  /// Frame clear color, RRGGBBAA. Call before submitting geometry.
  static void Clear(uint32_t rgba);

  /// Opens a render-world scope with an identity pixel camera.
  template <typename Body> static void World(Body &&body) {
    enterWorld(nullptr);
    try {
      std::forward<Body>(body)();
    } catch (...) {
      exitWorld();
      throw;
    }
    exitWorld();
  }

  /// Opens a render-world scope with an explicit Camera2D.
  template <typename Body>
  static void World(const Camera2D &camera, Body &&body) {
    enterWorld(&camera);
    try {
      std::forward<Body>(body)();
    } catch (...) {
      exitWorld();
      throw;
    }
    exitWorld();
  }

  /// Nests an axis-aligned clip rectangle in render-world pixels.
  template <typename Body> static void Clip(const RectF &rect, Body &&body) {
    enterClip(rect);
    try {
      std::forward<Body>(body)();
    } catch (...) {
      exitClip();
      throw;
    }
    exitClip();
  }

  /// Draws the sampled frame(s) of an AnimatedSprite. The position is the
  /// anchor point: bottom-centre by default. It never advances animation time.
  static void AnimatedSprite(
    const ::cass::engine::AnimatedSprite &sprite, Vector2<float> position,
    AnimatedSpriteDrawOptions options = {}
  );

  static void Sprite(const SpriteProperties &properties);
  static void Rectangle(const RectangleProperties &properties);
  static void Circle(const CircleProperties &properties);
  static void Line(const LineProperties &properties);
  static void Text(const TextProperties &properties);

  /// Draws a render-world snapshot of every body in the physics world. Call
  /// inside `Render::World` when a diagnostic overlay is requested; drawing it
  /// never changes the physics world.
  static void PhysicsDebug(
    const PhysicsWorld2D &world, const PhysicsDebugDraw &options = {}
  );

  [[nodiscard]] static RenderStats Stats();
  [[nodiscard]] static Vector2<float> ViewportSize();

private:
  static void enterWorld(const Camera2D *camera);
  static void exitWorld();
  static void enterClip(const RectF &rect);
  static void exitClip();
};

namespace detail {
/// Application lifecycle hooks; game code normally never calls these.
void BeginRenderFrame();
void EndRenderFrame();
bool RenderFrameActive() noexcept;
} // namespace detail

} // namespace cass::engine
