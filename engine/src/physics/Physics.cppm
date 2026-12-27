module;
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

export module cass.engine.physics;

export import cass.engine.core.geometry;
export import cass.engine.physics.types;

export namespace cass::engine {

class PhysicsWorld2D;

/// A stable, non-owning reference to a body. The world is the owner. Destroy
/// the body or its world and the reference becomes invalid; a new body never
/// reuses an old handle.
class BodyHandle {
public:
  BodyHandle() = default;

  explicit operator bool() const noexcept { return m_slot != 0; }
  friend bool operator==(const BodyHandle &, const BodyHandle &) = default;

  std::uint64_t id() const noexcept { return m_slot; }

private:
  friend class PhysicsWorld2D;

  BodyHandle(std::uint64_t world, std::uint32_t slot, std::uint32_t generation)
      : m_world(world), m_slot(slot), m_generation(generation) {}

  std::uint64_t m_world = 0;
  std::uint64_t m_slot = 0;
  std::uint32_t m_generation = 0;
};

/// Identifies all static boxes added from one tile-map query. Removing the
/// group removes every box that still exists, including after individual
/// bodies were destroyed.
class StaticColliderGroup {
public:
  StaticColliderGroup() = default;
  explicit operator bool() const noexcept { return m_slot != 0; }
  friend bool operator==(
    const StaticColliderGroup &, const StaticColliderGroup &
  ) = default;

private:
  friend class PhysicsWorld2D;
  StaticColliderGroup(std::uint64_t world, std::uint64_t slot)
      : m_world(world), m_slot(slot) {}
  std::uint64_t m_world = 0;
  std::uint64_t m_slot = 0;
};

/// One body in a complete render snapshot. `sleeping` mirrors the simulation;
/// it is intended for diagnostics and does not affect the physics state.
struct PhysicsBodyView {
  BodyHandle handle{};
  PhysicsView view{};
  BodyType type = BodyType::Dynamic;
  bool sleeping = false;
};

/// An independent 2D rigid-body world. It owns all bodies; the application
/// owns the world. Positions and sizes are metres, velocities m/s, forces N
/// and impulses N*s. Y points up, matching `gravityY = -9.81`.
class PhysicsWorld2D {
public:
  explicit PhysicsWorld2D(const PhysicsWorld2DOptions &options = {});
  ~PhysicsWorld2D();

  PhysicsWorld2D(const PhysicsWorld2D &) = delete;
  PhysicsWorld2D &operator=(const PhysicsWorld2D &) = delete;
  PhysicsWorld2D(PhysicsWorld2D &&) noexcept;
  PhysicsWorld2D &operator=(PhysicsWorld2D &&) noexcept;

  BodyHandle addBody(const BodyDesc &desc);
  BodyHandle addCircle(const CircleBodyDesc &desc);
  BodyHandle addBox(const BoxBodyDesc &desc);
  BodyHandle addAabb(const BoxBodyDesc &desc);
  void destroyBody(BodyHandle handle);
  void clearBodies();
  [[nodiscard]] bool isValid(BodyHandle handle) const noexcept;
  [[nodiscard]] std::size_t bodyCount() const noexcept;

  /// Converts pixel rectangles from render space (Y down, top-left origin) to
  /// static bodies in physical space (Y up, centre origin). The current
  /// `pixelsPerMeter` is applied once, here at the boundary.
  StaticColliderGroup addStaticBoxes(std::span<const PixelBox> boxes);
  void removeStaticBoxes(StaticColliderGroup group);

  [[nodiscard]] Vector2<float> position(BodyHandle handle) const;
  [[nodiscard]] float rotation(BodyHandle handle) const;
  [[nodiscard]] Vector2<float> linearVelocity(BodyHandle handle) const;
  [[nodiscard]] float angularVelocity(BodyHandle handle) const;
  [[nodiscard]] bool isSleeping(BodyHandle handle) const;
  [[nodiscard]] const PhysicsShape &shape(BodyHandle handle) const;

  /// Returns an immutable render-world snapshot. `position` and shape data are
  /// in pixels, Y points down and rotation is in render-world radians. A box
  /// view carries its full `size`; a circle view carries its `radius`. The
  /// other shape-specific field is zero. The snapshot remains valid after the
  /// body is changed or destroyed.
  [[nodiscard]] PhysicsView view(BodyHandle handle) const;
  /// Returns render-world snapshots of every body in slot order. Intended for
  /// diagnostics; simulation code should keep using `step` and body queries.
  [[nodiscard]] std::vector<PhysicsBodyView> views() const;
  /// Reuses `out` to avoid per-frame allocations in diagnostics/debug draw.
  void views(std::vector<PhysicsBodyView> &out) const;

  void setPosition(BodyHandle handle, Vector2<float> position);
  void setRotation(BodyHandle handle, float rotation);
  void setLinearVelocity(BodyHandle handle, Vector2<float> velocity);
  void setAngularVelocity(BodyHandle handle, float angularVelocity);
  void applyForce(BodyHandle handle, Vector2<float> force);
  void applyImpulse(BodyHandle handle, Vector2<float> impulse);

  [[nodiscard]] Vector2<float> gravity() const noexcept;
  void setGravity(Vector2<float> gravity);
  [[nodiscard]] float pixelsPerMeter() const noexcept;

  /// Converts a point between render-world pixels (Y down) and physical
  /// metres (Y up). These helpers do not alter the simulation.
  [[nodiscard]] Vector2<float> toPixels(Vector2<float> meters) const noexcept;
  [[nodiscard]] Vector2<float> toMeters(Vector2<float> pixels) const noexcept;

  /// Fixed-step accumulator. Call once per frame with the frame's seconds.
  void step(float deltaSeconds);
  [[nodiscard]] PhysicsStats stats() const noexcept;

private:
  struct Impl;
  std::unique_ptr<Impl> m_impl;
};

} // namespace cass::engine
