module;
#include <cmath>

export module cass.engine.graphics.camera2d;

export import cass.engine.graphics.types;

export namespace cass::engine {

/// 2D orthographic camera with a centered viewport anchor (Y down).
struct Camera2D {
  Vec2 position{0.0f, 0.0f};
  // Additional screen-space displacement from the viewport center.
  Vec2 offset{0.0f, 0.0f};
  float zoom = 1.0f;
  float rotation = 0.0f; // radians

  /// Builds a Vulkan-compatible orthographic view-projection matrix
  /// (row-major). Maps screen/world coordinates so +X is right and +Y is down,
  /// with Z in [0, 1].
  static Mat4 MakeScreenOrtho(float viewportWidth, float viewportHeight) {
    // cass::linear::Matrix4::ortho(left, right, bottom, top, near, far)
    // In Vulkan NDC: x in [-1, 1] (left->right), y in [-1, 1] (top=-1,
    // bottom=+1).
    Mat4 proj =
      Mat4::ortho(0.0f, viewportWidth, 0.0f, viewportHeight, -1.0f, 1.0f);
    // Adjust Z from OpenGL [-1, 1] to Vulkan [0, 1].
    proj.m[2][2] = -0.5f;
    proj.m[2][3] = 0.5f;
    return proj;
  }

  Mat4 getViewProjection(float viewportWidth, float viewportHeight) const {
    Mat4 proj = MakeScreenOrtho(viewportWidth, viewportHeight);
    Vec2 screenOffset{
      viewportWidth * 0.5f + offset.x, viewportHeight * 0.5f + offset.y
    };

    Mat4 view = Mat4::identity();
    view.translate(screenOffset);
    if (zoom != 1.0f) {
      view.scale(Vec3(zoom, zoom, 1.0f));
    }
    if (rotation != 0.0f) {
      view.rotateZ(-rotation);
    }
    view.translate(Vec2(-position.x, -position.y));

    return proj * view;
  }

  Vec2 screenToWorld(
    Vec2 screenPos, float viewportWidth, float viewportHeight
  ) const {
    Vec2 screenOffset{
      viewportWidth * 0.5f + offset.x, viewportHeight * 0.5f + offset.y
    };
    Vec2 p = screenPos - screenOffset;
    float invZoom = (zoom != 0.0f) ? (1.0f / zoom) : 1.0f;
    p = p * invZoom;
    if (rotation != 0.0f) {
      float c = std::cos(rotation);
      float s = std::sin(rotation);
      p = Vec2(p.x * c - p.y * s, p.x * s + p.y * c);
    }
    return p + position;
  }

  Vec2 worldToScreen(
    Vec2 worldPos, float viewportWidth, float viewportHeight
  ) const {
    Vec2 p = worldPos - position;
    if (rotation != 0.0f) {
      float c = std::cos(-rotation);
      float s = std::sin(-rotation);
      p = Vec2(p.x * c - p.y * s, p.x * s + p.y * c);
    }
    return (p * zoom) +
           Vec2(
             viewportWidth * 0.5f + offset.x, viewportHeight * 0.5f + offset.y
           );
  }
};

} // namespace cass::engine
