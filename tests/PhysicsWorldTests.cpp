#include <array>
#include <cmath>
#include <iostream>
#include <stdexcept>

import cass.engine.physics;

using namespace cass::engine;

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

  const Vec2 metres = world.toMeters({80.0f, -160.0f});
  check(near(metres.x, 1.0f) && near(metres.y, 2.0f),
        "pixel-to-metre conversion applies scale and flips Y");
  const Vec2 pixels = world.toPixels({1.0f, 2.0f});
  check(near(pixels.x, 80.0f) && near(pixels.y, -160.0f),
        "metre-to-pixel conversion is the inverse mapping");

  const BodyHandle falling = world.addCircle(
    CircleBodyDesc{
      .position = {1.0f, 5.0f},
      .radius = 0.5f,
    }
  );
  check(world.bodyCount() == 1 && world.isValid(falling),
        "a circle adds one live body");
  world.step(1.0f / 60.0f);
  check(world.linearVelocity(falling).y < -0.16f,
        "gravity accelerates a dynamic body along negative Y");
  check(world.position(falling).y < 5.0f,
        "a falling body moves in the gravity direction");

  const std::array<PixelBox, 2> boxes{{
    {.x = 0.0f, .y = 0.0f, .width = 160.0f, .height = 80.0f},
    {.x = 160.0f, .y = 0.0f, .width = 160.0f, .height = 80.0f},
  }};
  PhysicsWorld2D staticWorld(
    PhysicsWorld2DOptions{.pixelsPerMeter = 80.0f}
  );
  const StaticColliderGroup group = staticWorld.addStaticBoxes(boxes);
  check(staticWorld.bodyCount() == 2,
        "the pixel boxes become two static bodies");
  staticWorld.removeStaticBoxes(group);
  check(staticWorld.bodyCount() == 0,
        "removing a collider group removes all its bodies");
  expectThrows<std::out_of_range>(
    [&] { staticWorld.removeStaticBoxes(group); },
    "a removed group cannot be removed twice"
  );

  const BodyHandle first = world.addCircle({.position = {4.0f, 2.0f}});
  PhysicsWorld2D other(
    PhysicsWorld2DOptions{.pixelsPerMeter = 80.0f}
  );
  expectThrows<std::invalid_argument>(
    [&] { (void)other.position(first); },
    "a handle cannot be used with another world"
  );
  world.destroyBody(first);
  check(!world.isValid(first), "destroying a body invalidates its handle");
  expectThrows<std::out_of_range>(
    [&] { (void)world.position(first); },
    "using a destroyed handle throws"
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
  check(floorWorld.position(ball).y > 0.2f && floorWorld.position(ball).y < 0.3f,
        "a falling circle rests on the converted static floor");

  if (gFailures != 0) {
    std::cerr << gFailures << " physics test(s) failed\n";
    return 1;
  }
  std::cout << "physics_world_tests: all checks passed\n";
  return 0;
}
