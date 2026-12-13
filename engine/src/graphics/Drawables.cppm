module;
#include <cstdint>
#include <string_view>

export module cass.engine.graphics.drawables;

export import cass.engine.graphics.text.font;
export import cass.engine.graphics.types;
export import cass.engine.graphics.vulkan.texture;

export namespace cass::engine {

// Packed color format: 0xRRGGBBAA.

struct SpriteProperties {
  Vec2 position{0.0f, 0.0f};
  Vec2 size{0.0f, 0.0f};
  UVRect uv{};
  TextureHandle texture{};
  uint32_t color = 0xFFFFFFFF;
  float rotation = 0.0f;
  Vec2 pivot{0.0f, 0.0f};
  float cornerRadius = 0.0f;
  bool flipX = false;
  bool flipY = false;
  float layer = 0.0f;
};

struct RectangleProperties {
  Vec2 position{0.0f, 0.0f};
  Vec2 size{100.0f, 100.0f};
  uint32_t color = 0xFFFFFFFF;
  uint32_t borderColor = 0x00000000;
  float borderWidth = 0.0f;
  float cornerRadius = 0.0f;
  float rotation = 0.0f;
  Vec2 pivot{0.0f, 0.0f};
  float layer = 0.0f;
};

struct CircleProperties {
  Vec2 position{0.0f, 0.0f};
  float radius = 50.0f;
  Vec2 scale{1.0f, 1.0f};
  uint32_t color = 0xFFFFFFFF;
  uint32_t borderColor = 0x00000000;
  float borderWidth = 0.0f;
  Vec2 pivot{0.5f, 0.5f};
  float layer = 0.0f;
};

struct LineProperties {
  Vec2 start{0.0f, 0.0f};
  Vec2 end{100.0f, 100.0f};
  float thickness = 2.0f;
  uint32_t color = 0xFFFFFFFF;
  float layer = 0.0f;
};

struct TextProperties {
  FontHandle font{};
  std::string_view text{};
  Vec2 position{0.0f, 0.0f};
  float fontSize = 32.0f;
  uint32_t color = 0xFFFFFFFF;
  uint32_t outlineColor = 0x00000000;
  float outlineWidth = 0.0f;
  float maxWidth = 0.0f;
  float lineSpacing = 1.0f;
  TextAlign align = TextAlign::Left;
  float layer = 0.0f;
};

} // namespace cass::engine
