#include <array>
#include <atomic>
#include <cstdlib>
#include <iostream>
#include <new>

import cass.engine.physics;

using namespace cass::engine;

namespace {
std::atomic<bool> gTrack{false};
std::atomic<std::size_t> gAllocations{0};

void *allocate(std::size_t size) {
  if (gTrack.load(std::memory_order_relaxed)) {
    gAllocations.fetch_add(1, std::memory_order_relaxed);
  }
  if (void *memory = std::malloc(size == 0 ? 1 : size)) {
    return memory;
  }
  throw std::bad_alloc();
}
} // namespace

void *operator new(std::size_t size) { return allocate(size); }
void *operator new[](std::size_t size) { return allocate(size); }
void operator delete(void *memory) noexcept { std::free(memory); }
void operator delete[](void *memory) noexcept { std::free(memory); }
void operator delete(void *memory, std::size_t) noexcept { std::free(memory); }
void operator delete[](void *memory, std::size_t) noexcept { std::free(memory); }

int main() {
  PhysicsWorld2D world(
    PhysicsWorld2DOptions{.pixelsPerMeter = 80.0f, .gravityY = -9.81f}
  );
  world.addStaticBoxes(
    std::array<PixelBox, 1>{{
      {.x = -480.0f, .y = 240.0f, .width = 960.0f, .height = 40.0f},
    }}
  );
  for (int i = 0; i < 96; ++i) {
    world.addCircle(
      CircleBodyDesc{
        .position = {
          static_cast<float>(i % 12) * 0.55f,
          static_cast<float>(i / 12) * 0.55f,
        },
        .radius = 0.22f,
      }
    );
  }

  for (int i = 0; i < 300; ++i) {
    world.step(1.0f / 60.0f);
  }

  gAllocations.store(0, std::memory_order_relaxed);
  gTrack.store(true, std::memory_order_relaxed);
  for (int i = 0; i < 120; ++i) {
    world.step(1.0f / 60.0f);
  }
  gTrack.store(false, std::memory_order_relaxed);

  const std::size_t allocations =
    gAllocations.load(std::memory_order_relaxed);
  if (allocations != 0) {
    std::cerr << "FAIL: PhysicsWorld2D::step allocated " << allocations
              << " times after warm-up\n";
    return 1;
  }
  std::cout << "physics_allocation_tests: all checks passed\n";
  return 0;
}
