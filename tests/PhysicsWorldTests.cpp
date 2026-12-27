#include <array>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <variant>
#include <vector>
#include <cass_linear.hpp>

import cass.engine.physics;

using namespace cass::engine;
using cass::linear::Vector2;

namespace {

int gFailures = 0;

void check(bool condition, const char *message) {
  if (!condition) {
    std::cerr << "FAIL: " << message << '\n';
    ++gFailures;
  }
}

bool near(float a, float b, float epsilon = 0.0001f) {
  return std::fabs(a - b) < epsilon;
}

template <typename Exception, typename Callable>
void expectThrows(Callable &&callable, const char *message) {
  try {
    callable();
  } catch (const Exception &) {
    return;
  } catch (...) {
  }
  std::cerr << "FAIL: expected exception: " << message << '\n';
  ++gFailures;
}

} // namespace

int main() {
  PhysicsWorld2D world(
    PhysicsWorld2DOptions{
      .pixelsPerMeter = 80.0f,
      .gravityY = -9.81f,
    }
  );

  const Vector2<float> metres = world.toMeters({80.0f, -160.0f});
  check(
    near(metres.x, 1.0f) && near(metres.y, 2.0f),
    "pixel-to-metre conversion applies scale and flips Y"
  );
  const Vector2<float> pixels = world.toPixels({1.0f, 2.0f});
  check(
    near(pixels.x, 80.0f) && near(pixels.y, -160.0f),
    "metre-to-pixel conversion is the inverse mapping"
  );

  PhysicsWorld2D viewWorld(
    PhysicsWorld2DOptions{.pixelsPerMeter = 80.0f, .gravityY = 0.0f}
  );
  const BodyHandle viewCircle = viewWorld.addCircle(
    CircleBodyDesc{
      .position = {1.0f, 2.0f},
      .radius = 0.375f,
    }
  );
  viewWorld.setRotation(viewCircle, 0.3f);
  const PhysicsView circleView = viewWorld.view(viewCircle);
  check(
    circleView.shape == PhysicsViewShape::Circle,
    "a circle view identifies its shape"
  );
  check(
    near(circleView.position.x, 80.0f) && near(circleView.position.y, -160.0f),
    "a circle view position is in render-world pixels with Y down"
  );
  check(
    near(circleView.radius, 30.0f) && near(circleView.size.x, 0.0f) &&
      near(circleView.size.y, 0.0f),
    "a circle view carries its radius in pixels and no box size"
  );
  check(
    near(circleView.rotation, -0.3f),
    "a view converts physical CCW rotation to render-world clockwise"
  );

  const BodyHandle viewBox = viewWorld.addBox(
    BoxBodyDesc{
      .position = {-1.5f, 0.75f},
      .halfExtents = {1.0f, 0.5f},
      .rotation = 0.25f,
    }
  );
  const PhysicsView boxView = viewWorld.view(viewBox);
  check(
    boxView.shape == PhysicsViewShape::Box, "a box view identifies its shape"
  );
  check(
    near(boxView.position.x, -120.0f) && near(boxView.position.y, -60.0f),
    "a box view position is in render-world pixels with Y down"
  );
  check(
    near(boxView.size.x, 160.0f) && near(boxView.size.y, 80.0f) &&
      near(boxView.radius, 0.0f),
    "a box view carries full pixel size and no circle radius"
  );
  check(
    near(boxView.rotation, -0.25f),
    "a box view rotation is ready for the renderer"
  );

  viewWorld.setPosition(viewBox, {3.0f, 4.0f});
  viewWorld.setRotation(viewBox, 0.9f);
  const PhysicsView movedBox = viewWorld.view(viewBox);
  check(
    near(boxView.position.x, -120.0f) && near(boxView.position.y, -60.0f) &&
      near(boxView.size.x, 160.0f) && near(boxView.rotation, -0.25f),
    "an existing view is a snapshot independent of later body changes"
  );
  check(
    near(movedBox.position.x, 240.0f) && near(movedBox.position.y, -320.0f) &&
      near(movedBox.rotation, -0.9f),
    "a fresh view reflects the current body transform"
  );

  const std::vector<PhysicsBodyView> beforeDestroy = viewWorld.views();
  check(
    beforeDestroy.size() == 2 && beforeDestroy[1].handle == viewBox &&
      beforeDestroy[1].type == BodyType::Dynamic &&
      beforeDestroy[1].view.shape == PhysicsViewShape::Box,
    "views() returns every body with its handle and diagnostic metadata"
  );
  viewWorld.destroyBody(viewBox);
  check(
    beforeDestroy.size() == 2 && near(beforeDestroy[1].view.size.x, 160.0f) &&
      viewWorld.views().size() == 1,
    "a full view snapshot survives body destruction"
  );
  expectThrows<std::out_of_range>(
    [&] { (void)viewWorld.view(viewBox); }, "view() rejects a destroyed handle"
  );
  const BodyHandle falling = world.addCircle(
    CircleBodyDesc{
      .position = {1.0f, 5.0f},
      .radius = 0.5f,
    }
  );
  check(
    world.bodyCount() == 1 && world.isValid(falling),
    "a circle adds one live body"
  );
  world.step(1.0f / 60.0f);
  check(
    world.linearVelocity(falling).y < -0.16f,
    "gravity accelerates a dynamic body along negative Y"
  );
  check(
    world.position(falling).y < 5.0f,
    "a falling body moves in the gravity direction"
  );

  const std::array<PixelBox, 2> boxes{{
    {.x = 0.0f, .y = 0.0f, .width = 160.0f, .height = 80.0f},
    {.x = 160.0f, .y = 0.0f, .width = 160.0f, .height = 80.0f},
  }};
  PhysicsWorld2D staticWorld(PhysicsWorld2DOptions{.pixelsPerMeter = 80.0f});
  const StaticColliderGroup group = staticWorld.addStaticBoxes(boxes);
  check(
    staticWorld.bodyCount() == 2, "the pixel boxes become two static bodies"
  );
  staticWorld.removeStaticBoxes(group);
  check(
    staticWorld.bodyCount() == 0,
    "removing a collider group removes all its bodies"
  );
  expectThrows<std::out_of_range>(
    [&] { staticWorld.removeStaticBoxes(group); },
    "a removed group cannot be removed twice"
  );

  const BodyHandle first = world.addCircle({.position = {4.0f, 2.0f}});
  PhysicsWorld2D other(PhysicsWorld2DOptions{.pixelsPerMeter = 80.0f});
  expectThrows<std::invalid_argument>(
    [&] { (void)other.position(first); },
    "a handle cannot be used with another world"
  );
  expectThrows<std::invalid_argument>(
    [&] { (void)other.view(viewCircle); },
    "view() rejects a handle from another world"
  );
  world.destroyBody(first);
  check(!world.isValid(first), "destroying a body invalidates its handle");
  expectThrows<std::out_of_range>(
    [&] { (void)world.position(first); }, "using a destroyed handle throws"
  );

  expectThrows<std::invalid_argument>(
    [] {
      PhysicsWorld2D invalid(PhysicsWorld2DOptions{.pixelsPerMeter = 0.0f});
      (void)invalid;
    },
    "zero pixelsPerMeter is rejected"
  );
  PhysicsWorld2D floorWorld(
    PhysicsWorld2DOptions{
      .pixelsPerMeter = 80.0f,
      .gravityY = -9.81f,
    }
  );
  floorWorld.addStaticBoxes(
    std::array<PixelBox, 1>{{
      {.x = 0.0f, .y = 0.0f, .width = 320.0f, .height = 80.0f},
    }}
  );
  const BodyHandle ball = floorWorld.addCircle(
    CircleBodyDesc{
      .position = floorWorld.toMeters({160.0f, -40.0f}),
      .radius = 0.25f,
      .restitution = 0.0f,
    }
  );
  for (int i = 0; i < 180 && !floorWorld.isSleeping(ball); ++i) {
    floorWorld.step(1.0f / 60.0f);
  }
  check(
    floorWorld.position(ball).y > 0.2f && floorWorld.position(ball).y < 0.3f,
    "a falling circle rests on the converted static floor"
  );

  PhysicsWorld2D boxWorld(
    PhysicsWorld2DOptions{
      .pixelsPerMeter = 80.0f,
      .gravityY = -9.81f,
    }
  );
  boxWorld.addStaticBoxes(
    std::array<PixelBox, 1>{{
      {.x = 144.0f, .y = 40.0f, .width = 256.0f, .height = 96.0f},
    }}
  );
  const BodyHandle droppedBox = boxWorld.addBox(
    BoxBodyDesc{
      .position = boxWorld.toMeters({272.0f, 12.0f}),
      .halfExtents = {0.6f, 0.35f},
      .rotation = 0.25f,
      .angularVelocity = 0.8f,
      .density = 1.0f,
      .friction = 0.5f,
      .restitution = 0.35f,
    }
  );
  const auto *boxShape = std::get_if<BoxShape>(&boxWorld.shape(droppedBox));
  check(
    boxShape != nullptr && near(boxShape->rotation, 0.0f),
    "addBox stores its rotation once on the rigid body"
  );
  for (int i = 0; i < 240 && !boxWorld.isSleeping(droppedBox); ++i) {
    boxWorld.step(1.0f / 60.0f);
  }
  check(
    boxWorld.isSleeping(droppedBox) &&
      std::fabs(boxWorld.rotation(droppedBox)) < 0.02f &&
      std::fabs(boxWorld.position(droppedBox).y + 0.15f) < 0.012f,
    "a rotated box settles flat on its supporting face"
  );

  if (gFailures != 0) {
    std::cerr << gFailures << " physics test(s) failed\n";
    return 1;
  }
  std::cout << "physics_world_tests: all checks passed\n";
  return 0;
}
