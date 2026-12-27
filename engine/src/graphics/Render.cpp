module;
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

module cass.engine.graphics.render;

import cass.engine.graphics.detail.active_renderer;
import cass.engine.graphics.renderer2d;
import cass.engine.physics;

namespace cass::engine {

namespace {

using detail::activeRenderer;

struct RenderScopeState {
  bool frameActive = false;
  int worldDepth = 0;
  int clipDepth = 0;
  std::vector<std::optional<Camera2D>> cameras;
};

RenderScopeState &scopeState() {
  static thread_local RenderScopeState state;
  return state;
}

void requireFrame(const char *operation) {
  if (!scopeState().frameActive) {
    throw std::logic_error(
      std::string(operation) +
      " is only valid while Application is processing a frame."
    );
  }
}

[[nodiscard]] uint32_t withOpacity(uint32_t rgba, float opacity) {
  const float alpha = static_cast<float>(rgba & 0xFFu) * opacity;
  const uint32_t a =
    static_cast<uint32_t>(std::clamp(std::lround(alpha), 0L, 255L));
  return (rgba & 0xFFFFFF00u) | a;
}

} // namespace

namespace detail {

void BeginRenderFrame() {
  auto &state = scopeState();
  state = {};
  state.frameActive = true;
  activeRenderer().resetCamera();
}

void EndRenderFrame() {
  auto &state = scopeState();
  state = {};
}

bool RenderFrameActive() noexcept { return scopeState().frameActive; }

} // namespace detail

void Render::Clear(uint32_t rgba) {
  requireFrame("Render::Clear");
  activeRenderer().setClearColor(Color::FromHex(rgba));
}

void Render::enterWorld(const Camera2D *camera) {
  requireFrame("Render::World");
  auto &state = scopeState();
  if (state.clipDepth != 0) {
    throw std::logic_error(
      "Render::World cannot change camera inside an active Clip scope."
    );
  }
  state.cameras.emplace_back();
  if (state.worldDepth > 0) {
    // The caller's camera cannot be read back from Renderer2D, so nested
    // worlds are intentionally not supported. This avoids silently restoring
    // a screen camera in place of the enclosing one.
    state.cameras.pop_back();
    throw std::logic_error("Render::World scopes cannot be nested.");
  }
  if (camera) {
    activeRenderer().setCamera(*camera);
  } else {
    activeRenderer().resetCamera();
  }
  ++state.worldDepth;
}

void Render::exitWorld() {
  auto &state = scopeState();
  if (state.worldDepth <= 0) {
    return;
  }
  --state.worldDepth;
  activeRenderer().resetCamera();
  if (!state.cameras.empty()) {
    state.cameras.pop_back();
  }
}

void Render::enterClip(const RectF &rect) {
  requireFrame("Render::Clip");
  activeRenderer().pushClipRect(rect);
  ++scopeState().clipDepth;
}

void Render::exitClip() {
  if (scopeState().clipDepth <= 0) {
    return;
  }
  activeRenderer().popClipRect();
  --scopeState().clipDepth;
}

void Render::AnimatedSprite(
  const ::cass::engine::AnimatedSprite &sprite, Vector2<float> position,
  AnimatedSpriteDrawOptions options
) {
  requireFrame("Render::AnimatedSprite");
  const AnimatedSpriteSample sample = sprite.sample();
  const SpriteSheetLayout &layout = sprite.layout();
  const Vector2<float> native{
    static_cast<float>(layout.grid().frameWidth),
    static_cast<float>(layout.grid().frameHeight),
  };
  const Vector2<float> size = {
    options.size.x > 0.0f ? options.size.x : native.x,
    options.size.y > 0.0f ? options.size.y : native.y,
  };
  if (
    !std::isfinite(position.x) || !std::isfinite(position.y) ||
    !std::isfinite(size.x) || !std::isfinite(size.y) || size.x <= 0.0f ||
    size.y <= 0.0f || !std::isfinite(options.anchor.x) ||
    !std::isfinite(options.anchor.y) || !std::isfinite(options.rotation) ||
    !std::isfinite(options.layer)
  ) {
    throw std::invalid_argument(
      "Render::AnimatedSprite needs finite geometry and positive size."
    );
  }

  for (std::size_t index = 0; index < sample.count; ++index) {
    const AnimatedSpriteSample::Layer &layer = sample.layers[index];
    const UVRect uv = layout.cellUV(layer.cell);
    Render::Sprite(
      SpriteProperties{
        .position = position,
        .size = size,
        .uv = uv,
        .texture = sprite.texture(),
        .color = withOpacity(options.color, layer.opacity),
        .rotation = options.rotation,
        .pivot = options.anchor,
        .cornerRadius = 0.0f,
        .flipX = options.flipX,
        .flipY = options.flipY,
        .layer = options.layer,
      }
    );
  }
}

void Render::Sprite(const SpriteProperties &properties) {
  requireFrame("Render::Sprite");
  auto &r = activeRenderer();
  TextureHandle texture =
    properties.texture ? properties.texture : r.getWhiteTexture();
  const auto vulkanTexture =
    std::dynamic_pointer_cast<VulkanTexture>(texture);
  if (!vulkanTexture) {
    throw std::invalid_argument(
      "Render::Sprite requires an engine-managed texture resource."
    );
  }

  Vector2<float> size = properties.size;
  if (size.x <= 0.0f && size.y <= 0.0f) {
    Vector2<float> texSize = texture->size();
    size.x = texSize.x * std::abs(properties.uv.u1 - properties.uv.u0);
    size.y = texSize.y * std::abs(properties.uv.v1 - properties.uv.v0);
  }

  const float u0 = properties.flipX ? properties.uv.u1 : properties.uv.u0;
  const float u1 = properties.flipX ? properties.uv.u0 : properties.uv.u1;
  const float v0 = properties.flipY ? properties.uv.v1 : properties.uv.v0;
  const float v1 = properties.flipY ? properties.uv.v0 : properties.uv.v1;

  DrawInstanceData instance{};
  instance.pos = properties.position;
  instance.size = size;
  instance.uvMin = {u0, v0};
  instance.uvMax = {u1, v1};
  instance.color = Color::FromHex(properties.color);
  instance.pivot = properties.pivot;
  instance.rotation = properties.rotation;
  instance.cornerRadius = properties.cornerRadius;
  instance.textureIndex = vulkanTexture->getBindlessIndex();
  instance.mode = static_cast<uint32_t>(RenderMode::Sprite);
  r.submitInstance(instance, properties.layer);
}

void Render::Rectangle(const RectangleProperties &properties) {
  requireFrame("Render::Rectangle");
  DrawInstanceData instance{};
  instance.pos = properties.position;
  instance.size = properties.size;
  instance.color = Color::FromHex(properties.color);
  instance.borderColor = Color::FromHex(properties.borderColor);
  instance.borderWidth = properties.borderWidth;
  instance.cornerRadius = properties.cornerRadius;
  instance.rotation = properties.rotation;
  instance.pivot = properties.pivot;
  instance.mode = static_cast<uint32_t>(RenderMode::RectSDF);
  activeRenderer().submitInstance(instance, properties.layer);
}

void Render::Circle(const CircleProperties &properties) {
  requireFrame("Render::Circle");
  DrawInstanceData instance{};
  instance.pos = properties.position;
  instance.size = {
    properties.radius * 2.0f * properties.scale.x,
    properties.radius * 2.0f * properties.scale.y,
  };
  instance.color = Color::FromHex(properties.color);
  instance.borderColor = Color::FromHex(properties.borderColor);
  instance.borderWidth = properties.borderWidth;
  instance.pivot = properties.pivot;
  instance.mode = static_cast<uint32_t>(RenderMode::CircleSDF);
  activeRenderer().submitInstance(instance, properties.layer);
}

void Render::Line(const LineProperties &properties) {
  requireFrame("Render::Line");
  const Vector2<float> delta = properties.end - properties.start;
  const float length = delta.magnitude();
  if (length <= 0.0f && properties.thickness <= 0.0f) {
    return;
  }
  const Vector2<float> center = (properties.start + properties.end) * 0.5f;
  const float angle = std::atan2(delta.y, delta.x);

  DrawInstanceData instance{};
  instance.pos = center;
  instance.size = {length + properties.thickness, properties.thickness};
  instance.color = Color::FromHex(properties.color);
  instance.pivot = {0.5f, 0.5f};
  instance.rotation = angle;
  instance.cornerRadius = properties.thickness * 0.5f;
  instance.mode = static_cast<uint32_t>(RenderMode::RectSDF);
  activeRenderer().submitInstance(instance, properties.layer);
}

void Render::Text(const TextProperties &properties) {
  requireFrame("Render::Text");
  if (!properties.font || properties.text.empty()) {
    return;
  }
  properties.font.drawText(
    properties.text, properties.position, properties.fontSize,
    Color::FromHex(properties.color), Color::FromHex(properties.outlineColor),
    properties.outlineWidth, properties.maxWidth, properties.lineSpacing,
    properties.align, properties.layer
  );
}

void Render::PhysicsDebug(
  const PhysicsWorld2D &world, const PhysicsDebugDraw &options
) {
  requireFrame("Render::PhysicsDebug");
  static thread_local std::vector<PhysicsBodyView> debugViews;
  world.views(debugViews);
  for (const PhysicsBodyView &body : debugViews) {
    const PhysicsView &view = body.view;
    const uint32_t border =
      body.type == BodyType::Static
        ? options.staticColor
        : (body.sleeping ? options.sleepingColor : options.dynamicColor);
    if (view.shape == PhysicsViewShape::Circle) {
      Render::Circle(
        CircleProperties{
          .position = view.position,
          .radius = view.radius,
          .color = 0x00000000,
          .borderColor = border,
          .borderWidth = options.lineWidth,
          .pivot = {0.5f, 0.5f},
          .layer = options.layer,
        }
      );
    } else {
      Render::Rectangle(
        RectangleProperties{
          .position = view.position,
          .size = view.size,
          .color = 0x00000000,
          .borderColor = border,
          .borderWidth = options.lineWidth,
          .rotation = view.rotation,
          .pivot = {0.5f, 0.5f},
          .layer = options.layer,
        }
      );
    }
  }
}

RenderStats Render::Stats() {
  requireFrame("Render::Stats");
  return activeRenderer().getStats();
}

Vector2<float> Render::ViewportSize() {
  requireFrame("Render::ViewportSize");
  return activeRenderer().getViewportSize();
}

} // namespace cass::engine
