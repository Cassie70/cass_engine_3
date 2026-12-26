#include <cmath>
#include <iostream>
#include <stdexcept>

import cass.engine.world.level2d;

using namespace cass::engine;

namespace {

enum class TestTile : unsigned { Ground = 1, Flower };
enum class TestLayer : int { Ground = 0, Decor = 1 };

int gFailures = 0;

void check(bool condition, const char *message) {
  if (!condition) {
    std::cerr << "FAIL: " << message << '\n';
    ++gFailures;
  }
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

bool near(float a, float b) { return std::fabs(a - b) < 0.00001f; }

} // namespace

int main() {
  Level2D<TestTile, TestLayer> level;
  expectThrows<std::logic_error>(
    [&] { level.add(TestTile::Flower, {0.0f, 0.0f}); },
    "placements require an explicit active layer"
  );
  expectThrows<std::out_of_range>(
    [&] { level.useLayer(TestLayer::Ground); },
    "an undefined layer cannot be selected"
  );

  level.addLayer(TestLayer::Ground);
  level.addLayer(TestLayer::Decor);
  expectThrows<std::invalid_argument>(
    [&] { level.addLayer(TestLayer::Ground); }, "layers are unique"
  );
  level.useLayer(TestLayer::Ground);

  const PixelBox platform{
    .x = -240.0f, .y = 168.0f, .width = 480.0f, .height = 96.0f
  };
  level.addSolid(TestTile::Ground, platform);
  level.addSolid(
    PixelBox{.x = 480.0f, .y = 0.0f, .width = 32.0f, .height = 64.0f}
  );

  level.useLayer(TestLayer::Decor);
  level.add(TestTile::Flower, {-120.0f, 136.0f});
  level.addRect(
    TestTile::Flower,
    PixelBox{.x = 16.0f, .y = 24.0f, .width = 64.0f, .height = 32.0f}
  );

  check(level.layers().size() == 2, "two layers were declared");
  check(
    level.placements().size() == 3, "each visual placement is recorded once"
  );
  check(
    level.solids().size() == 2,
    "only explicit solid declarations become collision geometry"
  );
  check(
    near(level.solids()[0].x, platform.x) &&
      near(level.solids()[0].y, platform.y) &&
      near(level.solids()[0].width, platform.width) &&
      near(level.solids()[0].height, platform.height),
    "the solid view keeps the authored render-world rectangle"
  );
  check(
    level.placements()[0].kind == LevelPlacementKind::Rect &&
      level.placements()[0].layer == TestLayer::Ground,
    "a solid tile records its render placement on the active layer"
  );
  check(
    level.placements().size() == 3 && level.solids().size() == 2,
    "an invisible solid is not turned into a visual"
  );
  check(
    level.placements()[1].kind == LevelPlacementKind::Tile &&
      level.placements()[2].kind == LevelPlacementKind::Rect,
    "tile and rectangle placements remain distinct"
  );
  check(
    near(level.placements()[1].bounds.x, -120.0f) &&
      near(level.placements()[1].bounds.y, 136.0f),
    "tile placements keep their top-left pixel"
  );

  expectThrows<std::invalid_argument>(
    [&] {
      level.addSolid(
        PixelBox{.x = 0.0f, .y = 0.0f, .width = 0.0f, .height = 8.0f}
      );
    },
    "a solid needs positive size"
  );
  expectThrows<std::invalid_argument>(
    [&] { level.add(TestTile{}, {0.0f, 0.0f}); }, "zero tile ids are rejected"
  );
  expectThrows<std::invalid_argument>(
    [&] { level.add(TestTile::Flower, {NAN, 0.0f}); },
    "non-finite tile positions are rejected"
  );
  expectThrows<std::out_of_range>(
    [&] { level.addLayer(static_cast<TestLayer>(-1)); },
    "negative layer ids are rejected"
  );

  if (gFailures != 0) {
    std::cerr << gFailures << " level test(s) failed\n";
    return 1;
  }
  std::cout << "level_tests: all checks passed\n";
  return 0;
}
