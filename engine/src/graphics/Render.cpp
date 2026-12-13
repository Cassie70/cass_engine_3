module;
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <stdexcept>
#include <string_view>

module cass.engine.graphics.render;

namespace cass::engine {

namespace {
Renderer2D *s_activeRenderer = nullptr;

Color unpackRgba(uint32_t rgba) {
  constexpr float kByteToFloat = 1.0f / 255.0f;
  return {
    static_cast<float>((rgba >> 24) & 0xFF) * kByteToFloat,
    static_cast<float>((rgba >> 16) & 0xFF) * kByteToFloat,
    static_cast<float>((rgba >> 8) & 0xFF) * kByteToFloat,
    static_cast<float>(rgba & 0xFF) * kByteToFloat,
  };
}
} // namespace

void Render::BindRenderer(Renderer2D *renderer) { s_activeRenderer = renderer; }

Renderer2D &Render::active() {
  if (s_activeRenderer == nullptr) {
    throw std::runtime_error(
      "Render::active() called with no active Renderer2D bound."
    );
  }
  return *s_activeRenderer;
}

void Render::SetClearColor(uint32_t rgba) {
  active().setClearColor(unpackRgba(rgba));
}

void Render::BeginCamera(const Camera2D &camera) { active().setCamera(camera); }

void Render::EndCamera() { active().resetCamera(); }

void Render::PushClipRect(const RectF &rect) { active().pushClipRect(rect); }

void Render::PopClipRect() { active().popClipRect(); }

void Render::Sprite(const SpriteProperties &properties) {
  auto &r = active();
  TextureHandle tex =
    properties.texture ? properties.texture : r.getWhiteTexture();

  Vec2 size = properties.size;
  if (size.x <= 0.0f && size.y <= 0.0f) {
    Vec2 texSize = tex->getSize();
    size.x = texSize.x * std::abs(properties.uv.u1 - properties.uv.u0);
    size.y = texSize.y * std::abs(properties.uv.v1 - properties.uv.v0);
  }

  float u0 = properties.flipX ? properties.uv.u1 : properties.uv.u0;
  float u1 = properties.flipX ? properties.uv.u0 : properties.uv.u1;
  float v0 = properties.flipY ? properties.uv.v1 : properties.uv.v0;
  float v1 = properties.flipY ? properties.uv.v0 : properties.uv.v1;

  DrawInstanceData inst;
  inst.pos = properties.position;
  inst.size = size;
  inst.uvMin = {u0, v0};
  inst.uvMax = {u1, v1};
  inst.color = unpackRgba(properties.color);
  inst.pivot = properties.pivot;
  inst.rotation = properties.rotation;
  inst.cornerRadius = properties.cornerRadius;
  inst.textureIndex = tex->getBindlessIndex();
  inst.mode = static_cast<uint32_t>(RenderMode::Sprite);

  r.submitInstance(inst, properties.layer);
}

void Render::Rectangle(const RectangleProperties &properties) {
  DrawInstanceData inst;
  inst.pos = properties.position;
  inst.size = properties.size;
  inst.color = unpackRgba(properties.color);
  inst.borderColor = unpackRgba(properties.borderColor);
  inst.borderWidth = properties.borderWidth;
  inst.cornerRadius = properties.cornerRadius;
  inst.rotation = properties.rotation;
  inst.pivot = properties.pivot;
  inst.mode = static_cast<uint32_t>(RenderMode::RectSDF);

  active().submitInstance(inst, properties.layer);
}

void Render::Circle(const CircleProperties &properties) {
  DrawInstanceData inst;
  inst.pos = properties.position;
  inst.size = {
    properties.radius * 2.0f * properties.scale.x,
    properties.radius * 2.0f * properties.scale.y
  };
  inst.color = unpackRgba(properties.color);
  inst.borderColor = unpackRgba(properties.borderColor);
  inst.borderWidth = properties.borderWidth;
  inst.pivot = properties.pivot;
  inst.mode = static_cast<uint32_t>(RenderMode::CircleSDF);

  active().submitInstance(inst, properties.layer);
}

void Render::Line(const LineProperties &properties) {
  Vec2 delta = properties.end - properties.start;
  float len = delta.magnitude();
  if (len <= 0.0f && properties.thickness <= 0.0f) {
    return;
  }
  Vec2 center = (properties.start + properties.end) * 0.5f;
  float angle = std::atan2(delta.y, delta.x);

  DrawInstanceData inst;
  inst.pos = center;
  inst.size = {len + properties.thickness, properties.thickness};
  inst.color = unpackRgba(properties.color);
  inst.pivot = {0.5f, 0.5f};
  inst.rotation = angle;
  inst.cornerRadius = properties.thickness * 0.5f;
  inst.mode = static_cast<uint32_t>(RenderMode::RectSDF);

  active().submitInstance(inst, properties.layer);
}

void Render::Text(const TextProperties &properties) {
  if (!properties.font || properties.text.empty()) {
    return;
  }
  properties.font->drawText(
    active(), properties.text, properties.position, properties.fontSize,
    unpackRgba(properties.color), unpackRgba(properties.outlineColor),
    properties.outlineWidth, properties.maxWidth, properties.lineSpacing,
    properties.align, properties.layer
  );
}

TextureHandle Render::LoadTexture(
  const std::filesystem::path &path, TextureFilter filter, TextureWrap wrap
) {
  return active().loadTexture(path, filter, wrap);
}

TextureHandle Render::CreateTexture(
  uint32_t width, uint32_t height, const void *rgbaPixels, TextureFilter filter,
  TextureWrap wrap
) {
  return active().createTexture(width, height, rgbaPixels, filter, wrap);
}

FontHandle Render::LoadFont(
  const std::filesystem::path &ttfPath, float atlasGlyphSize, float pxRange
) {
  return Font::LoadFromFile(active(), ttfPath, atlasGlyphSize, pxRange);
}

FontHandle Render::LoadFontAtlas(
  const std::filesystem::path &jsonPath, const std::filesystem::path &pngPath
) {
  return Font::LoadFromAtlas(active(), jsonPath, pngPath);
}

RenderStats Render::GetStats() { return active().getStats(); }

Vec2 Render::GetViewportSize() { return active().getViewportSize(); }

} // namespace cass::engine
