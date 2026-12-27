module;
#include <cstddef>
#include <cstdint>
#include <variant>

export module cass.engine.physics.types;

export import cass.engine.graphics.types;

export namespace cass::engine {

enum class BodyType {
  Static,
  Dynamic,
  Kinematic,
};

/// All physical lengths are metres and all angles are radians.
struct CircleShape {
  float radius = 0.5f;
};

struct BoxShape {
  Vector2<float> halfExtents{0.5f, 0.5f};
  /// Extra local rotation relative to the body's rotation, in radians.
  float rotation = 0.0f;
};

using PhysicsShape = std::variant<CircleShape, BoxShape>;

struct PhysicsMaterial {
  /// Mass per square metre for bodies without an explicit mass.
  float density = 1.0f;
  float friction = 0.5f;
  float restitution = 0.2f;
};

struct BodyDesc {
  BodyType type = BodyType::Dynamic;
  /// Position of the body origin in metres (Y points up).
  Vector2<float> position{0.0f, 0.0f};
  float rotation = 0.0f;
  /// Metres per second.
  Vector2<float> linearVelocity{0.0f, 0.0f};
  /// Radians per second.
  float angularVelocity = 0.0f;
  PhysicsShape shape = CircleShape{};
  PhysicsMaterial material{};
  /// Kilograms. Values <= 0 compute mass from shape area and density.
  float mass = 0.0f;
};

/// Declarative options for the common circle case. A value omitted here keeps
/// the default from the corresponding nested field above.
struct CircleBodyDesc {
  Vector2<float> position{0.0f, 0.0f};
  float radius = 0.5f;
  Vector2<float> linearVelocity{0.0f, 0.0f};
  float angularVelocity = 0.0f;
  float density = 1.0f;
  float friction = 0.5f;
  float restitution = 0.2f;
  float mass = 0.0f;
  BodyType type = BodyType::Dynamic;
};

struct BoxBodyDesc {
  Vector2<float> position{0.0f, 0.0f};
  Vector2<float> halfExtents{0.5f, 0.5f};
  /// Full box orientation in radians. It is stored on the rigid body only.
  float rotation = 0.0f;
  Vector2<float> linearVelocity{0.0f, 0.0f};
  float angularVelocity = 0.0f;
  float density = 1.0f;
  float friction = 0.5f;
  float restitution = 0.2f;
  float mass = 0.0f;
  BodyType type = BodyType::Dynamic;
};

/// `pixelsPerMeter` only converts render-world pixels to physical metres.
/// Gravity is expressed in metres per second squared, with Y pointing up.
struct PhysicsWorld2DOptions {
  float pixelsPerMeter = 100.0f;
  float gravityX = 0.0f;
  float gravityY = -9.81f;
  double fixedStep = 1.0 / 120.0;
  int maxSubSteps = 8;
  /// Larger frame deltas are clamped to this many seconds before stepping.
  float maxFrameTime = 0.1f;
};

struct PhysicsStats {
  std::size_t bodyCount = 0;
  std::size_t sleepingCount = 0;
  std::size_t contactCount = 0;
};

enum class PhysicsViewShape {
  Circle,
  Box,
};

/// Immutable render-world snapshot of a body. It contains no reference to the
/// simulation, so later physics changes cannot alter a view already taken.
///
/// `position`, `size`, `radius` and the render-world rotation are already
/// converted at the physics/render boundary. The renderer never needs to
/// apply `pixelsPerMeter` or flip a physical axis itself.
struct PhysicsView {
  /// Body origin (its centre for circles and boxes) in render-world pixels,
  /// with Y pointing down.
  Vector2<float> position{0.0f, 0.0f};
  /// Box only: full width and height in render-world pixels.
  Vector2<float> size{0.0f, 0.0f};
  /// Circle only: radius in render-world pixels.
  float radius = 0.0f;
  /// Rotation in render-world radians (clockwise in the Y-down world).
  float rotation = 0.0f;
  PhysicsViewShape shape = PhysicsViewShape::Circle;
};

} // namespace cass::engine
