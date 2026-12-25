export module cass.engine.core.geometry;

export namespace cass::engine {

/// Axis-aligned rectangle in render world pixels. Its origin is the top-left
/// corner because render coordinates have Y pointing down.
struct PixelBox {
  float x = 0.0f;
  float y = 0.0f;
  float width = 0.0f;
  float height = 0.0f;
};

struct PixelBounds {
  float minX = 0.0f;
  float minY = 0.0f;
  float maxX = 0.0f;
  float maxY = 0.0f;
};

} // namespace cass::engine
