#include "Render.hpp"
#include <cmath>
#include <stdexcept>

namespace cass::engine {

namespace {
Renderer2D *s_activeRenderer = nullptr;
}

void Render::BindRenderer(Renderer2D *renderer) { s_activeRenderer = renderer; }

Renderer2D &Render::active() {
  if (s_activeRenderer == nullptr) {
    throw std::runtime_error(
      "Render::active() called with no active Renderer2D bound."
    );
  }
  return *s_activeRenderer;
}

void Render::SetClearColor(const Color &color) {
  active().setClearColor(color);
}

void Render::BeginCamera(const Camera2D &camera) { active().setCamera(camera); }

void Render::EndCamera() { active().resetCamera(); }

void Render::PushClipRect(const RectF &rect) { active().pushClipRect(rect); }

void Render::PopClipRect() { active().popClipRect(); }

void Render::Sprite(const SpriteDesc &desc) {
  auto &r = active();
  TextureHandle tex = desc.texture ? desc.texture : r.getWhiteTexture();

  Vec2 size = desc.size;
  if (size.x <= 0.0f && size.y <= 0.0f) {
    Vec2 texSize = tex->getSize();
    size.x = texSize.x * std::abs(desc.uv.u1 - desc.uv.u0);
    size.y = texSize.y * std::abs(desc.uv.v1 - desc.uv.v0);
  }

  float u0 = desc.flipX ? desc.uv.u1 : desc.uv.u0;
  float u1 = desc.flipX ? desc.uv.u0 : desc.uv.u1;
  float v0 = desc.flipY ? desc.uv.v1 : desc.uv.v0;
  float v1 = desc.flipY ? desc.uv.v0 : desc.uv.v1;

  DrawInstanceData inst;
  inst.pos = desc.position;
  inst.size = size;
  inst.uvMin = {u0, v0};
  inst.uvMax = {u1, v1};
  inst.color = desc.color;
  inst.pivot = desc.pivot;
  inst.rotation = desc.rotation;
  inst.cornerRadius = desc.cornerRadius;
  inst.textureIndex = tex->getBindlessIndex();
  inst.mode = static_cast<uint32_t>(RenderMode::Sprite);

  r.submitInstance(inst, desc.layer);
}

void Render::Rect(const RectDesc &desc) {
  DrawInstanceData inst;
  inst.pos = desc.position;
  inst.size = desc.size;
  inst.color = desc.color;
  inst.borderColor = desc.borderColor;
  inst.borderWidth = desc.borderWidth;
  inst.cornerRadius = desc.cornerRadius;
  inst.rotation = desc.rotation;
  inst.pivot = desc.pivot;
  inst.mode = static_cast<uint32_t>(RenderMode::RectSDF);

  active().submitInstance(inst, desc.layer);
}

void Render::Circle(const CircleDesc &desc) {
  DrawInstanceData inst;
  inst.pos = desc.position;
  inst.size = {desc.radius * 2.0f * desc.scale.x, desc.radius * 2.0f * desc.scale.y};
  inst.color = desc.color;
  inst.borderColor = desc.borderColor;
  inst.borderWidth = desc.borderWidth;
  inst.pivot = desc.pivot;
  inst.mode = static_cast<uint32_t>(RenderMode::CircleSDF);

  active().submitInstance(inst, desc.layer);
}

void Render::Line(const LineDesc &desc) {
  Vec2 delta = desc.end - desc.start;
  float len = delta.magnitude();
  if (len <= 0.0f && desc.thickness <= 0.0f) {
    return;
  }
  Vec2 center = (desc.start + desc.end) * 0.5f;
  float angle = std::atan2(delta.y, delta.x);

  DrawInstanceData inst;
  inst.pos = center;
  inst.size = {len + desc.thickness, desc.thickness};
  inst.color = desc.color;
  inst.pivot = {0.5f, 0.5f};
  inst.rotation = angle;
  inst.cornerRadius = desc.thickness * 0.5f;
  inst.mode = static_cast<uint32_t>(RenderMode::RectSDF);

  active().submitInstance(inst, desc.layer);
}

void Render::Text(const TextDesc &desc) {
  if (!desc.font || desc.text.empty()) {
    return;
  }
  desc.font->drawText(
    active(), desc.text, desc.position, desc.fontSize, desc.color,
    desc.outlineColor, desc.outlineWidth, desc.maxWidth, desc.lineSpacing,
    desc.align, desc.layer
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
