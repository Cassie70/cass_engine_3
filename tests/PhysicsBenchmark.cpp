#include <array>
#include <chrono>
#include <cstddef>
#include <iostream>

import cass.engine.physics;

using namespace cass::engine;

int main() {
  constexpr int bodiesPerRow = 24;
  constexpr int rows = 24;
  constexpr int frames = 600;

  PhysicsWorld2D world(
    PhysicsWorld2DOptions{
      .pixelsPerMeter = 80.0f,
      .gravityY = -9.81f,
    }
  );
  world.addStaticBoxes(
    std::array<PixelBox, 1>{{
      {.x = -480.0f, .y = 240.0f, .width = 960.0f, .height = 40.0f},
    }}
  );
  for (int row = 0; row < rows; ++row) {
    for (int column = 0; column < bodiesPerRow; ++column) {
      world.addCircle(
        CircleBodyDesc{
          .position = {
            static_cast<float>(column - bodiesPerRow / 2) * 0.55f,
            static_cast<float>(row) * 0.55f + 1.0f,
          },
          .radius = 0.22f,
          .friction = 0.5f,
          .restitution = 0.1f,
        }
      );
    }
  }

  for (int i = 0; i < 10; ++i) {
    world.step(1.0f / 60.0f);
  }

  const auto start = std::chrono::steady_clock::now();
  for (int i = 0; i < frames; ++i) {
    world.step(1.0f / 60.0f);
  }
  const auto end = std::chrono::steady_clock::now();
  const double milliseconds =
    std::chrono::duration<double, std::milli>(end - start).count();

  std::cout << "PhysicsWorld2D benchmark\n"
            << "  bodies: " << world.bodyCount() << '\n'
            << "  frames: " << frames << '\n'
            << "  total: " << milliseconds << " ms\n"
            << "  average: " << milliseconds / frames << " ms/frame\n";
  return 0;
}
