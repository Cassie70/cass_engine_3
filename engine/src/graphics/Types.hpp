#pragma once

#include <cass/linear/cass_linear.hpp>
#include <cstdint>

namespace cass::engine {

using Vec2 = cass::linear::Vector2<float>;
using Vec3 = cass::linear::Vector3<float>;
using Vec4 = cass::linear::Vector4<float>;
using Mat4 = cass::linear::Matrix4<float>;

struct Color {
  float r = 1.0f;
  float g = 1.0f;
  float b = 1.0f;
  float a = 1.0f;

  constexpr Vec4 toVec4() const { return Vec4(r, g, b, a); }

  static constexpr Color White() { return {1.0f, 1.0f, 1.0f, 1.0f}; }
  static constexpr Color Black() { return {0.0f, 0.0f, 0.0f, 1.0f}; }
  static constexpr Color Red() { return {1.0f, 0.0f, 0.0f, 1.0f}; }
  static constexpr Color Green() { return {0.0f, 1.0f, 0.0f, 1.0f}; }
  static constexpr Color Blue() { return {0.0f, 0.0f, 1.0f, 1.0f}; }
  static constexpr Color Yellow() { return {1.0f, 1.0f, 0.0f, 1.0f}; }
  static constexpr Color Cyan() { return {0.0f, 1.0f, 1.0f, 1.0f}; }
  static constexpr Color Magenta() { return {1.0f, 0.0f, 1.0f, 1.0f}; }
  static constexpr Color Transparent() { return {0.0f, 0.0f, 0.0f, 0.0f}; }

  static constexpr Color FromRGBA8(
    uint8_t r8, uint8_t g8, uint8_t b8, uint8_t a8 = 255
  ) {
    return {
      static_cast<float>(r8) / 255.0f,
      static_cast<float>(g8) / 255.0f,
      static_cast<float>(b8) / 255.0f,
      static_cast<float>(a8) / 255.0f,
    };
  }

  static constexpr Color FromHex(uint32_t rgba) {
    return {
      static_cast<float>((rgba >> 24) & 0xFF) / 255.0f,
      static_cast<float>((rgba >> 16) & 0xFF) / 255.0f,
      static_cast<float>((rgba >> 8) & 0xFF) / 255.0f,
      static_cast<float>(rgba & 0xFF) / 255.0f,
    };
  }
};

struct UVRect {
  float u0 = 0.0f;
  float v0 = 0.0f;
  float u1 = 1.0f;
  float v1 = 1.0f;

  static constexpr UVRect FromPixels(
    float x, float y, float w, float h, float texWidth, float texHeight
  ) {
    return {
      x / texWidth,
      y / texHeight,
      (x + w) / texWidth,
      (y + h) / texHeight,
    };
  }
};

struct RectF {
  float x = 0.0f;
  float y = 0.0f;
  float width = 0.0f;
  float height = 0.0f;
};

} // namespace cass::engine
