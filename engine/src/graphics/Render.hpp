#pragma once

#include "Camera2D.hpp"
#include "Renderer2D.hpp"
#include "Types.hpp"
#include "text/Font.hpp"
#include "vulkan/Texture.hpp"
#include <cstdint>
#include <filesystem>
#include <string_view>

namespace cass::engine {

struct SpriteDesc {
  Vec2 position{0.0f, 0.0f};
  Vec2 size{0.0f, 0.0f};
  UVRect uv{};
  TextureHandle texture{};
  Color color{};
  float rotation = 0.0f;
  Vec2 pivot{0.0f, 0.0f};
  float cornerRadius = 0.0f;
  bool flipX = false;
  bool flipY = false;
  float layer = 0.0f;
};

struct RectDesc {
  Vec2 position{0.0f, 0.0f};
  Vec2 size{100.0f, 100.0f};
  Color color{};
  Color borderColor{0.0f, 0.0f, 0.0f, 0.0f};
  float borderWidth = 0.0f;
  float cornerRadius = 0.0f;
  float rotation = 0.0f;
  Vec2 pivot{0.0f, 0.0f};
  float layer = 0.0f;
};

struct CircleDesc {
  Vec2 position{0.0f, 0.0f};
  float radius = 50.0f;
  Vec2 scale{1.0f, 1.0f};
  Color color{};
  Color borderColor{0.0f, 0.0f, 0.0f, 0.0f};
  float borderWidth = 0.0f;
  Vec2 pivot{0.5f, 0.5f};
  float layer = 0.0f;
};

struct LineDesc {
  Vec2 start{0.0f, 0.0f};
  Vec2 end{100.0f, 100.0f};
  float thickness = 2.0f;
  Color color{};
  float layer = 0.0f;
};

struct TextDesc {
  FontHandle font{};
  std::string_view text{};
  Vec2 position{0.0f, 0.0f};
  float fontSize = 32.0f;
  Color color{};
  Color outlineColor{0.0f, 0.0f, 0.0f, 0.0f};
  float outlineWidth = 0.0f;
  float maxWidth = 0.0f;
  float lineSpacing = 1.0f;
  TextAlign align = TextAlign::Left;
  float layer = 0.0f;
};

class Render {
public:
  static void BindRenderer(Renderer2D *renderer);

  static void SetClearColor(const Color &color);
  static void BeginCamera(const Camera2D &camera);
  static void EndCamera();
  static void PushClipRect(const RectF &rect);
  static void PopClipRect();

  static void Sprite(const SpriteDesc &desc);
  static void Rect(const RectDesc &desc);
  static void Circle(const CircleDesc &desc);
  static void Line(const LineDesc &desc);
  static void Text(const TextDesc &desc);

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

private:
  static Renderer2D &active();
};

} // namespace cass::engine
