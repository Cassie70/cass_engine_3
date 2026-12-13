module;
#include <cstdint>
#include <filesystem>

export module cass.engine.graphics.render;

export import cass.engine.graphics.camera2d;
export import cass.engine.graphics.drawables;
export import cass.engine.graphics.sprite_animation;
export import cass.engine.graphics.text.font;
export import cass.engine.graphics.types;
export import cass.engine.graphics.vulkan.texture;

export namespace cass::engine {

/// Immediate-mode drawing facade. Every call targets the renderer owned by the
/// running `Application`; calling it with no application running throws
/// `std::logic_error`.
class Render {
public:
  static void SetClearColor(uint32_t rgba);
  static void BeginCamera(const Camera2D &camera);
  static void EndCamera();
  static void PushClipRect(const RectF &rect);
  static void PopClipRect();

  static void Sprite(const SpriteProperties &desc);

  /// Submits every sprite of an animation state in a single call:
  /// `Render::AnimatedSprite(animator.frame({...}))`.
  static void AnimatedSprite(const SpriteFrame &frame);

  static void Rectangle(const RectangleProperties &desc);
  static void Circle(const CircleProperties &desc);
  static void Line(const LineProperties &desc);
  static void Text(const TextProperties &desc);

  static TextureHandle LoadTexture(
    const std::filesystem::path &path,
    TextureFilter filter = TextureFilter::Linear,
    TextureWrap wrap = TextureWrap::ClampToEdge
  );
  static TextureHandle CreateTexture(
    uint32_t width, uint32_t height, const void *rgbaPixels,
    TextureFilter filter = TextureFilter::Linear,
    TextureWrap wrap = TextureWrap::ClampToEdge
  );

  static FontHandle LoadFont(
    const std::filesystem::path &ttfPath, float atlasGlyphSize = 48.0f,
    float pxRange = 6.0f
  );
  static FontHandle LoadFontAtlas(
    const std::filesystem::path &jsonPath, const std::filesystem::path &pngPath
  );

  static RenderStats GetStats();
  static Vec2 GetViewportSize();
};

} // namespace cass::engine
