module;
#include <cmath>

export module cass.engine.graphics.camera2d;

export import cass.engine.graphics.types;

export namespace cass::engine {

/// 2D orthographic camera with a centered viewport anchor (Y down).
struct Camera2D {
  Vector2<float> position{0.0f, 0.0f};
  // Additional screen-space displacement from the viewport center.
  Vector2<float> offset{0.0f, 0.0f};
  float zoom = 1.0f;
  float rotation = 0.0f; // radians

  /// Builds a Vulkan-compatible orthographic view-projection matrix
  /// (row-major). Maps screen/world coordinates so +X is right and +Y is down,
  /// with Z in [0, 1].
  static Matrix4<float> MakeScreenOrtho(float viewportWidth, float viewportHeight) {
    // cass::linear::Matrix4<float>::ortho(left, right, bottom, top, near, far)
    // In Vulkan NDC: x in [-1, 1] (left->right), y in [-1, 1] (top=-1,
    // bottom=+1).
    Matrix4<float> proj =
      Matrix4<float>::ortho(0.0f, viewportWidth, 0.0f, viewportHeight, -1.0f, 1.0f);
    // Adjust Z from OpenGL [-1, 1] to Vulkan [0, 1].
    proj.m[2][2] = -0.5f;
    proj.m[2][3] = 0.5f;
    return proj;
  }

  Matrix4<float> getViewProjection(float viewportWidth, float viewportHeight) const {
    Matrix4<float> proj = MakeScreenOrtho(viewportWidth, viewportHeight);
    Vector2<float> screenOffset{
      viewportWidth * 0.5f + offset.x, viewportHeight * 0.5f + offset.y
    };

    Matrix4<float> view = Matrix4<float>::identity();
    view.translate(screenOffset);
    if (zoom != 1.0f) {
      view.scale(Vector3<float>(zoom, zoom, 1.0f));
    }
    if (rotation != 0.0f) {
      view.rotateZ(-rotation);
    }
    view.translate(Vector2<float>(-position.x, -position.y));

    return proj * view;
  }

  Vector2<float> screenToWorld(
    Vector2<float> screenPos, float viewportWidth, float viewportHeight
  ) const {
    Vector2<float> screenOffset{
      viewportWidth * 0.5f + offset.x, viewportHeight * 0.5f + offset.y
    };
    Vector2<float> p = screenPos - screenOffset;
    float invZoom = (zoom != 0.0f) ? (1.0f / zoom) : 1.0f;
    p = p * invZoom;
    if (rotation != 0.0f) {
      float c = std::cos(rotation);
      float s = std::sin(rotation);
      p = Vector2<float>(p.x * c - p.y * s, p.x * s + p.y * c);
    }
    return p + position;
  }

  Vector2<float> worldToScreen(
    Vector2<float> worldPos, float viewportWidth, float viewportHeight
  ) const {
    Vector2<float> p = worldPos - position;
    if (rotation != 0.0f) {
      float c = std::cos(-rotation);
      float s = std::sin(-rotation);
      p = Vector2<float>(p.x * c - p.y * s, p.x * s + p.y * c);
    }
    return (p * zoom) +
           Vector2<float>(
             viewportWidth * 0.5f + offset.x, viewportHeight * 0.5f + offset.y
           );
  }
};

} // namespace cass::engine
