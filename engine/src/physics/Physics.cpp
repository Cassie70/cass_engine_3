module;
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

#include <linear/cass_linear.hpp>

module cass.engine.physics;

import cass.physics.body;
import cass.physics.collision;
import cass.physics.shape;
import cass.physics.solver;
import cass.physics.transform;

namespace cass::engine {

namespace phys = cass::physics;
using cass::linear::Vector2;

namespace {

std::atomic<std::uint64_t> g_nextWorldId{1};
std::atomic<std::uint64_t> g_nextGeneration{1};

[[nodiscard]] Vector2<double> toPhysVec(Vector2<float> v) {
  return {static_cast<double>(v.x), static_cast<double>(v.y)};
}

[[nodiscard]] Vector2<float> toEngineVec(Vector2<double> v) {
  return {static_cast<float>(v.x), static_cast<float>(v.y)};
}

[[nodiscard]] phys::Shape toPhysShape(const PhysicsShape &shape) {
  return std::visit(
    [](const auto &s) -> phys::Shape {
      using T = std::decay_t<decltype(s)>;
      if constexpr (std::is_same_v<T, CircleShape>) {
        return phys::Circle{.radius = static_cast<double>(s.radius)};
      } else {
        return phys::Obb{
          .halfExtents = toPhysVec(s.halfExtents),
          .rotation = static_cast<double>(s.rotation),
        };
      }
    },
    shape
  );
}

[[nodiscard]] std::pair<double, double> computeMassAndInertia(
  const PhysicsShape &shape, float density, float explicitMass
) {
  return std::visit(
    [&](const auto &s) -> std::pair<double, double> {
      using T = std::decay_t<decltype(s)>;
      if constexpr (std::is_same_v<T, CircleShape>) {
        const double radius = static_cast<double>(s.radius);
        const double area = std::numbers::pi * radius * radius;
        const double mass =
          explicitMass > 0.0f
            ? static_cast<double>(explicitMass)
            : std::max(0.001, area * static_cast<double>(density));
        return {mass, 0.5 * mass * radius * radius};
      } else {
        const double width = 2.0 * static_cast<double>(s.halfExtents.x);
        const double height = 2.0 * static_cast<double>(s.halfExtents.y);
        const double area = width * height;
        const double mass =
          explicitMass > 0.0f
            ? static_cast<double>(explicitMass)
            : std::max(0.001, area * static_cast<double>(density));
        return {mass, (1.0 / 12.0) * mass * (width * width + height * height)};
      }
    },
    shape
  );
}

void validateFinite(Vector2<float> value, const char *what) {
  if (!std::isfinite(value.x) || !std::isfinite(value.y)) {
    throw std::invalid_argument(std::string(what) + " must be finite.");
  }
}

void validateShape(const PhysicsShape &shape) {
  std::visit(
    [](const auto &value) {
      using T = std::decay_t<decltype(value)>;
      if constexpr (std::is_same_v<T, CircleShape>) {
        if (!std::isfinite(value.radius) || value.radius <= 0.0f) {
          throw std::invalid_argument(
            "Physics circle radius must be positive and finite."
          );
        }
      } else {
        if (
          !std::isfinite(value.halfExtents.x) ||
          !std::isfinite(value.halfExtents.y) || value.halfExtents.x <= 0.0f ||
          value.halfExtents.y <= 0.0f || !std::isfinite(value.rotation)
        ) {
          throw std::invalid_argument(
            "Physics box extents must be positive and its rotation finite."
          );
        }
      }
    },
    shape
  );
}

struct BodyEntry {
  phys::RigidBody body;
  phys::Shape backendShape;
  PhysicsShape shape;
  BodyType type = BodyType::Dynamic;
  std::uint32_t generation = 0;
};

} // namespace

struct PhysicsWorld2D::Impl {
  struct Group {
    std::vector<std::uint64_t> bodySlots;
  };

  Impl() : worldId(g_nextWorldId.fetch_add(1, std::memory_order_relaxed)) {}

  struct BroadphaseEntry {
    BodyEntry *entry = nullptr;
    double minX = 0.0;
    double maxX = 0.0;
    double minY = 0.0;
    double maxY = 0.0;
  };

  static BroadphaseEntry makeBroadphaseEntry(BodyEntry *entry) noexcept {
    const double px = entry->body.position.x;
    const double py = entry->body.position.y;
    double ex = 0.0;
    double ey = 0.0;
    if (const auto *circle = std::get_if<phys::Circle>(&entry->backendShape)) {
      ex = circle->radius;
      ey = circle->radius;
    } else if (
      const auto *obb = std::get_if<phys::Obb>(&entry->backendShape)
    ) {
      const double angle = entry->body.rotation + obb->rotation;
      const double c = std::abs(std::cos(angle));
      const double s = std::abs(std::sin(angle));
      ex = c * obb->halfExtents.x + s * obb->halfExtents.y;
      ey = s * obb->halfExtents.x + c * obb->halfExtents.y;
    }
    return BroadphaseEntry{
      .entry = entry,
      .minX = px - ex,
      .maxX = px + ex,
      .minY = py - ey,
      .maxY = py + ey,
    };
  }

  std::uint64_t worldId = 0;
  PhysicsWorld2DOptions options{};
  phys::ContactSolver solver{};
  double accumulator = 0.0;
  std::vector<std::optional<BodyEntry>> bodies;
  std::size_t aliveBodyCount = 0;
  std::vector<std::uint64_t> freeSlots;
  std::unordered_map<std::uint64_t, Group> groups;
  std::uint64_t nextGroupId = 1;
  PhysicsStats statistics{};
  std::vector<phys::RigidBody *> dynamicScratch;
  std::vector<BroadphaseEntry> broadphaseScratch;
  std::vector<phys::ContactConstraint> contactScratch;

  [[nodiscard]] bool owns(const BodyHandle &handle) const noexcept {
    return handle.m_world == worldId && handle.m_slot != 0;
  }

  BodyEntry &require(const BodyHandle &handle) {
    if (!owns(handle)) {
      throw std::invalid_argument(
        "BodyHandle does not belong to this PhysicsWorld2D."
      );
    }
    const auto index = static_cast<std::size_t>(handle.m_slot - 1);
    if (
      index >= bodies.size() || !bodies[index] ||
      bodies[index]->generation != handle.m_generation
    ) {
      throw std::out_of_range("BodyHandle refers to a destroyed body.");
    }
    return *bodies[index];
  }

  const BodyEntry &require(const BodyHandle &handle) const {
    return const_cast<Impl *>(this)->require(handle);
  }

  [[nodiscard]] std::size_t aliveCount() const noexcept {
    return aliveBodyCount;
  }

  BodyHandle insert(BodyDesc desc) {
    if (
      !std::isfinite(desc.position.x) || !std::isfinite(desc.position.y) ||
      !std::isfinite(desc.rotation) || !std::isfinite(desc.linearVelocity.x) ||
      !std::isfinite(desc.linearVelocity.y) ||
      !std::isfinite(desc.angularVelocity) || !std::isfinite(desc.mass)
    ) {
      throw std::invalid_argument("Physics body values must be finite.");
    }
    validateShape(desc.shape);

    const phys::Transform2D transform{
      .position = toPhysVec(desc.position),
      .rotation = static_cast<double>(desc.rotation),
    };
    phys::RigidBody body = phys::RigidBody::staticBody();
    if (desc.type == BodyType::Dynamic) {
      const auto [mass, inertia] =
        computeMassAndInertia(desc.shape, desc.material.density, desc.mass);
      body = phys::RigidBody::dynamic(mass, inertia, transform);
      body.linearVelocity = toPhysVec(desc.linearVelocity);
      body.angularVelocity = static_cast<double>(desc.angularVelocity);
    } else {
      body.position = transform.position;
      body.rotation = transform.rotation;
    }
    body.friction = static_cast<double>(desc.material.friction);
    body.restitution = static_cast<double>(desc.material.restitution);

    std::uint64_t slot = 0;
    bool reallocated = false;
    if (!freeSlots.empty()) {
      slot = freeSlots.back();
      freeSlots.pop_back();
    } else {
      reallocated = (bodies.size() == bodies.capacity());
      slot = bodies.size() + 1;
      bodies.emplace_back();
    }
    const auto generation =
      static_cast<std::uint32_t>(g_nextGeneration.fetch_add(1));
    bodies[static_cast<std::size_t>(slot - 1)] = BodyEntry{
      .body = std::move(body),
      .backendShape = toPhysShape(desc.shape),
      .shape = desc.shape,
      .type = desc.type,
      .generation = generation,
    };
    ++aliveBodyCount;
    // Warm-start keys contain RigidBody addresses; only invalidate when the
    // backing storage actually reallocates and moves existing entries.
    if (reallocated) {
      solver.clearWarmStart();
    }
    statistics.bodyCount = aliveBodyCount;
    return BodyHandle(worldId, slot, generation);
  }

  void eraseSlot(std::uint64_t slot) {
    if (slot == 0 || slot > bodies.size() || !bodies[slot - 1]) {
      return;
    }
    bodies[slot - 1].reset();
    --aliveBodyCount;
    solver.clearWarmStart();
    freeSlots.push_back(slot);
  }

  void stepFixed(double dt) {
    std::vector<phys::RigidBody *> &dynamicBodies = dynamicScratch;
    std::vector<BroadphaseEntry> &broadphase = broadphaseScratch;
    std::vector<phys::ContactConstraint> &contacts = contactScratch;
    dynamicBodies.clear();
    broadphase.clear();
    contacts.clear();
    broadphase.reserve(aliveBodyCount);
    dynamicBodies.reserve(aliveBodyCount);
    const Vector2<double> gravity{
      static_cast<double>(options.gravityX),
      static_cast<double>(options.gravityY),
    };
    for (auto &entry : bodies) {
      if (!entry) {
        continue;
      }
      if (entry->type == BodyType::Dynamic) {
        if (!entry->body.isSleeping()) {
          entry->body.applyForce(gravity * entry->body.mass);
          entry->body.integrate(dt);
        }
        dynamicBodies.push_back(&entry->body);
      }
      broadphase.push_back(makeBroadphaseEntry(&*entry));
    }

    // Sweep-and-Prune broadphase along X with Y AABB overlap test and sleeping
    // pair skipping before invoking narrowphase `phys::collide`.
    std::sort(
      broadphase.begin(), broadphase.end(),
      [](const BroadphaseEntry &a, const BroadphaseEntry &b) {
        return a.minX < b.minX;
      }
    );

    const std::size_t count = broadphase.size();
    for (std::size_t i = 0; i < count; ++i) {
      const BroadphaseEntry &ea = broadphase[i];
      BodyEntry *a = ea.entry;
      const bool aStatic = (a->type == BodyType::Static);
      const bool aSleeping = !aStatic && a->body.isSleeping();
      for (std::size_t j = i + 1; j < count; ++j) {
        const BroadphaseEntry &eb = broadphase[j];
        if (eb.minX > ea.maxX) {
          break;
        }
        if (eb.maxY < ea.minY || eb.minY > ea.maxY) {
          continue;
        }
        BodyEntry *b = eb.entry;
        const bool bStatic = (b->type == BodyType::Static);
        if (aStatic && bStatic) {
          continue;
        }
        const bool bSleeping = !bStatic && b->body.isSleeping();
        if ((aStatic || aSleeping) && (bStatic || bSleeping)) {
          continue;
        }
        const auto manifold = phys::collide(
          a->backendShape, a->body.transform(), b->backendShape,
          b->body.transform()
        );
        if (manifold) {
          contacts.push_back(
            phys::ContactConstraint{
              .bodyA = &a->body, .bodyB = &b->body, .manifold = *manifold
            }
          );
        }
      }
    }
    solver.solve(dynamicBodies, contacts, dt);

    std::size_t sleeping = 0;
    for (const phys::RigidBody *body : dynamicBodies) {
      if (body->isSleeping()) {
        ++sleeping;
      }
    }
    statistics.bodyCount = count;
    statistics.sleepingCount = sleeping;
    statistics.contactCount = contacts.size();
  }
};

PhysicsWorld2D::PhysicsWorld2D(const PhysicsWorld2DOptions &options)
    : m_impl(std::make_unique<Impl>()) {
  if (
    !std::isfinite(options.pixelsPerMeter) || options.pixelsPerMeter <= 0.0f
  ) {
    throw std::invalid_argument(
      "PhysicsWorld2D pixelsPerMeter must be positive and finite."
    );
  }
  if (!std::isfinite(options.gravityX) || !std::isfinite(options.gravityY)) {
    throw std::invalid_argument("PhysicsWorld2D gravity must be finite.");
  }
  if (!std::isfinite(options.fixedStep) || options.fixedStep <= 0.0) {
    throw std::invalid_argument(
      "PhysicsWorld2D fixedStep must be positive and finite."
    );
  }
  if (options.maxSubSteps <= 0) {
    throw std::invalid_argument(
      "PhysicsWorld2D maxSubSteps must be greater than zero."
    );
  }
  if (!std::isfinite(options.maxFrameTime) || options.maxFrameTime < 0.0f) {
    throw std::invalid_argument(
      "PhysicsWorld2D maxFrameTime must be finite and non-negative."
    );
  }
  m_impl->options = options;
}

PhysicsWorld2D::~PhysicsWorld2D() = default;
PhysicsWorld2D::PhysicsWorld2D(PhysicsWorld2D &&) noexcept = default;
PhysicsWorld2D &PhysicsWorld2D::operator=(PhysicsWorld2D &&) noexcept = default;

BodyHandle PhysicsWorld2D::addBody(const BodyDesc &desc) {
  return m_impl->insert(desc);
}

BodyHandle PhysicsWorld2D::addCircle(const CircleBodyDesc &desc) {
  return addBody(
    BodyDesc{
      .type = desc.type,
      .position = desc.position,
      .rotation = 0.0f,
      .linearVelocity = desc.linearVelocity,
      .angularVelocity = desc.angularVelocity,
      .shape = CircleShape{.radius = desc.radius},
      .material =
        PhysicsMaterial{
          .density = desc.density,
          .friction = desc.friction,
          .restitution = desc.restitution,
        },
      .mass = desc.mass,
    }
  );
}

BodyHandle PhysicsWorld2D::addBox(const BoxBodyDesc &desc) {
  return addBody(
    BodyDesc{
      .type = desc.type,
      .position = desc.position,
      .rotation = desc.rotation,
      .linearVelocity = desc.linearVelocity,
      .angularVelocity = desc.angularVelocity,
      .shape =
        BoxShape{
          .halfExtents = desc.halfExtents,
          .rotation = 0.0f,
        },
      .material =
        PhysicsMaterial{
          .density = desc.density,
          .friction = desc.friction,
          .restitution = desc.restitution,
        },
      .mass = desc.mass,
    }
  );
}

BodyHandle PhysicsWorld2D::addAabb(const BoxBodyDesc &desc) {
  BoxBodyDesc aabb = desc;
  aabb.rotation = 0.0f;
  return addBox(aabb);
}

void PhysicsWorld2D::destroyBody(BodyHandle handle) {
  m_impl->require(handle);
  m_impl->eraseSlot(handle.m_slot);
  m_impl->statistics.bodyCount = m_impl->aliveCount();
}

void PhysicsWorld2D::clearBodies() {
  m_impl->bodies.clear();
  m_impl->aliveBodyCount = 0;
  m_impl->freeSlots.clear();
  m_impl->groups.clear();
  m_impl->accumulator = 0.0;
  m_impl->solver.clearWarmStart();
  m_impl->statistics = {
    .bodyCount = 0,
    .sleepingCount = 0,
    .contactCount = 0,
  };
}

bool PhysicsWorld2D::isValid(BodyHandle handle) const noexcept {
  if (!m_impl || !m_impl->owns(handle)) {
    return false;
  }
  const auto index = static_cast<std::size_t>(handle.m_slot - 1);
  return index < m_impl->bodies.size() && m_impl->bodies[index] &&
         m_impl->bodies[index]->generation == handle.m_generation;
}

std::size_t PhysicsWorld2D::bodyCount() const noexcept {
  return m_impl ? m_impl->aliveCount() : 0;
}

StaticColliderGroup
PhysicsWorld2D::addStaticBoxes(std::span<const PixelBox> boxes) {
  for (const PixelBox &box : boxes) {
    if (
      !std::isfinite(box.x) || !std::isfinite(box.y) ||
      !std::isfinite(box.width) || !std::isfinite(box.height) ||
      box.width <= 0.0f || box.height <= 0.0f
    ) {
      throw std::invalid_argument(
        "Static pixel boxes need positive, finite dimensions."
      );
    }
  }
  const std::uint64_t id = m_impl->nextGroupId++;
  PhysicsWorld2D::Impl::Group group;
  group.bodySlots.reserve(boxes.size());
  for (const PixelBox &box : boxes) {
    const float centerX = box.x + box.width * 0.5f;
    const float centerY = box.y + box.height * 0.5f;
    const BodyHandle handle = addBox(
      BoxBodyDesc{
        .position = toMeters({centerX, centerY}),
        .halfExtents =
          {
            box.width / (2.0f * m_impl->options.pixelsPerMeter),
            box.height / (2.0f * m_impl->options.pixelsPerMeter),
          },
        .rotation = 0.0f,
        .type = BodyType::Static,
      }
    );
    group.bodySlots.push_back(handle.m_slot);
  }
  m_impl->groups.emplace(id, std::move(group));
  return StaticColliderGroup(m_impl->worldId, id);
}

void PhysicsWorld2D::removeStaticBoxes(StaticColliderGroup group) {
  if (group.m_world != m_impl->worldId) {
    throw std::invalid_argument(
      "StaticColliderGroup does not belong to this PhysicsWorld2D."
    );
  }
  const auto it = m_impl->groups.find(group.m_slot);
  if (it == m_impl->groups.end()) {
    throw std::out_of_range(
      "StaticColliderGroup was already removed or cleared."
    );
  }
  for (const std::uint64_t slot : it->second.bodySlots) {
    m_impl->eraseSlot(slot);
  }
  m_impl->groups.erase(it);
  m_impl->statistics.bodyCount = m_impl->aliveCount();
}

Vector2<float> PhysicsWorld2D::position(BodyHandle handle) const {
  return toEngineVec(m_impl->require(handle).body.position);
}

float PhysicsWorld2D::rotation(BodyHandle handle) const {
  return static_cast<float>(m_impl->require(handle).body.rotation);
}

Vector2<float> PhysicsWorld2D::linearVelocity(BodyHandle handle) const {
  return toEngineVec(m_impl->require(handle).body.linearVelocity);
}

float PhysicsWorld2D::angularVelocity(BodyHandle handle) const {
  return static_cast<float>(m_impl->require(handle).body.angularVelocity);
}

bool PhysicsWorld2D::isSleeping(BodyHandle handle) const {
  return m_impl->require(handle).body.isSleeping();
}

const PhysicsShape &PhysicsWorld2D::shape(BodyHandle handle) const {
  return m_impl->require(handle).shape;
}

PhysicsView PhysicsWorld2D::view(BodyHandle handle) const {
  const BodyEntry &entry = m_impl->require(handle);
  PhysicsView result{};
  result.position = toPixels(toEngineVec(entry.body.position));
  result.rotation = -static_cast<float>(entry.body.rotation);
  std::visit(
    [&](const auto &shape) {
      using T = std::decay_t<decltype(shape)>;
      if constexpr (std::is_same_v<T, CircleShape>) {
        result.shape = PhysicsViewShape::Circle;
        result.radius = shape.radius * m_impl->options.pixelsPerMeter;
      } else {
        result.shape = PhysicsViewShape::Box;
        result.size = {
          shape.halfExtents.x * 2.0f * m_impl->options.pixelsPerMeter,
          shape.halfExtents.y * 2.0f * m_impl->options.pixelsPerMeter,
        };
      }
    },
    entry.shape
  );
  return result;
}

void PhysicsWorld2D::views(std::vector<PhysicsBodyView> &out) const {
  out.clear();
  out.reserve(m_impl->aliveBodyCount);
  const float ppm = m_impl->options.pixelsPerMeter;
  for (std::size_t index = 0; index < m_impl->bodies.size(); ++index) {
    const auto &optionalEntry = m_impl->bodies[index];
    if (!optionalEntry) {
      continue;
    }
    const BodyEntry &entry = *optionalEntry;
    const BodyHandle handle(
      m_impl->worldId, static_cast<std::uint32_t>(index + 1), entry.generation
    );
    PhysicsView pv{};
    pv.position = toPixels(toEngineVec(entry.body.position));
    pv.rotation = -static_cast<float>(entry.body.rotation);
    if (const auto *circle = std::get_if<CircleShape>(&entry.shape)) {
      pv.shape = PhysicsViewShape::Circle;
      pv.radius = circle->radius * ppm;
    } else if (const auto *box = std::get_if<BoxShape>(&entry.shape)) {
      pv.shape = PhysicsViewShape::Box;
      pv.size = {box->halfExtents.x * 2.0f * ppm, box->halfExtents.y * 2.0f * ppm};
    }
    out.push_back(
      PhysicsBodyView{
        .handle = handle,
        .view = pv,
        .type = entry.type,
        .sleeping = entry.body.isSleeping(),
      }
    );
  }
}

std::vector<PhysicsBodyView> PhysicsWorld2D::views() const {
  std::vector<PhysicsBodyView> result;
  views(result);
  return result;
}

void PhysicsWorld2D::setPosition(BodyHandle handle, Vector2<float> value) {
  validateFinite(value, "Body position");
  auto &entry = m_impl->require(handle);
  entry.body.position = toPhysVec(value);
  entry.body.wake();
}

void PhysicsWorld2D::setRotation(BodyHandle handle, float value) {
  if (!std::isfinite(value)) {
    throw std::invalid_argument("Body rotation must be finite.");
  }
  auto &entry = m_impl->require(handle);
  entry.body.rotation = static_cast<double>(value);
  entry.body.wake();
}

void PhysicsWorld2D::setLinearVelocity(
  BodyHandle handle, Vector2<float> value
) {
  validateFinite(value, "Body velocity");
  auto &entry = m_impl->require(handle);
  entry.body.linearVelocity = toPhysVec(value);
  entry.body.wake();
}

void PhysicsWorld2D::setAngularVelocity(BodyHandle handle, float value) {
  if (!std::isfinite(value)) {
    throw std::invalid_argument("Body angular velocity must be finite.");
  }
  auto &entry = m_impl->require(handle);
  entry.body.angularVelocity = static_cast<double>(value);
  entry.body.wake();
}

void PhysicsWorld2D::applyForce(BodyHandle handle, Vector2<float> value) {
  validateFinite(value, "Force");
  auto &entry = m_impl->require(handle);
  entry.body.wake();
  entry.body.applyForce(toPhysVec(value));
}

void PhysicsWorld2D::applyImpulse(BodyHandle handle, Vector2<float> value) {
  validateFinite(value, "Impulse");
  auto &entry = m_impl->require(handle);
  entry.body.wake();
  entry.body.linearVelocity += toPhysVec(value) * entry.body.inverseMass();
}

Vector2<float> PhysicsWorld2D::gravity() const noexcept {
  return {m_impl->options.gravityX, m_impl->options.gravityY};
}

void PhysicsWorld2D::setGravity(Vector2<float> value) {
  validateFinite(value, "Gravity");
  m_impl->options.gravityX = value.x;
  m_impl->options.gravityY = value.y;
}

float PhysicsWorld2D::pixelsPerMeter() const noexcept {
  return m_impl->options.pixelsPerMeter;
}

Vector2<float> PhysicsWorld2D::toPixels(Vector2<float> meters) const noexcept {
  return {
    meters.x * m_impl->options.pixelsPerMeter,
    -meters.y * m_impl->options.pixelsPerMeter,
  };
}

Vector2<float> PhysicsWorld2D::toMeters(Vector2<float> pixels) const noexcept {
  return {
    pixels.x / m_impl->options.pixelsPerMeter,
    -pixels.y / m_impl->options.pixelsPerMeter,
  };
}

void PhysicsWorld2D::step(float deltaSeconds) {
  if (!std::isfinite(deltaSeconds) || deltaSeconds < 0.0f) {
    throw std::invalid_argument(
      "PhysicsWorld2D::step needs a finite, non-negative delta."
    );
  }
  const double delta = std::min(
    static_cast<double>(deltaSeconds),
    static_cast<double>(m_impl->options.maxFrameTime)
  );
  m_impl->accumulator += delta;
  int steps = 0;
  while (m_impl->accumulator >= m_impl->options.fixedStep &&
         steps < m_impl->options.maxSubSteps) {
    m_impl->stepFixed(m_impl->options.fixedStep);
    m_impl->accumulator -= m_impl->options.fixedStep;
    ++steps;
  }
  if (steps == m_impl->options.maxSubSteps) {
    m_impl->accumulator = 0.0;
  }
  m_impl->statistics.bodyCount = m_impl->aliveCount();
}

PhysicsStats PhysicsWorld2D::stats() const noexcept {
  return m_impl->statistics;
}

} // namespace cass::engine
