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
  Vec2 halfExtents{0.5f, 0.5f};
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
  Vec2 position{0.0f, 0.0f};
  float rotation = 0.0f;
  /// Metres per second.
  Vec2 linearVelocity{0.0f, 0.0f};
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
  Vec2 position{0.0f, 0.0f};
  float radius = 0.5f;
  Vec2 linearVelocity{0.0f, 0.0f};
  float angularVelocity = 0.0f;
  float density = 1.0f;
  float friction = 0.5f;
  float restitution = 0.2f;
  float mass = 0.0f;
  BodyType type = BodyType::Dynamic;
};

struct BoxBodyDesc {
  Vec2 position{0.0f, 0.0f};
  Vec2 halfExtents{0.5f, 0.5f};
  float rotation = 0.0f;
  Vec2 linearVelocity{0.0f, 0.0f};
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

struct PhysicsDebugDraw {
  float lineWidth = 1.5f;
  uint32_t dynamicColor = 0x55E6A5FF;
  uint32_t staticColor = 0x9BA8B8FF;
  uint32_t sleepingColor = 0x667080FF;
  float layer = 1000.0f;
};

} // namespace cass::engine
