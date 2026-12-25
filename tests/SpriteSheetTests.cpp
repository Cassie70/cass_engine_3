#include <cmath>
#include <cstdint>
#include <iostream>
#include <stdexcept>

import cass.engine.graphics.spritesheet;

using namespace cass::engine;

namespace {
int gFailures = 0;

void check(bool condition, const char *message) {
  if (!condition) {
    std::cerr << "FAIL: " << message << '\n';
    ++gFailures;
  }
}

bool near(float a, float b) { return std::fabs(a - b) < 0.00001f; }

template <typename Exception, typename Callable>
void expectThrows(Callable &&callable, const char *message) {
  try {
    callable();
  } catch (const Exception &) {
    return;
  } catch (...) {
    std::cerr << "FAIL: wrong exception type: " << message << '\n';
    ++gFailures;
    return;
  }
  std::cerr << "FAIL: did not throw: " << message << '\n';
  ++gFailures;
}
} // namespace

int main() {
  const SpriteSheetLayout layout = SpriteSheetLayout::Create(
    256, 256, {.frameWidth = 16, .frameHeight = 16}
  );
  check(layout.columns() == 16, "256 / 16 => 16 columns");
  check(layout.rows() == 16, "256 / 16 => 16 rows");
  check(layout.cellCount() == 256, "16 x 16 => 256 cells");
  check(layout.containsCell(0) && layout.containsCell(255), "cell bounds inclusive");
  check(!layout.containsCell(256), "cell 256 is outside the grid");

  const RectF first = layout.cellRect(0);
  check(
    near(first.x, 0.0f) && near(first.y, 0.0f) && near(first.width, 16.0f) &&
      near(first.height, 16.0f),
    "cell 0 is the top-left 16x16 square"
  );
  const RectF cell17 = layout.cellRect(17);
  check(
    near(cell17.x, 16.0f) && near(cell17.y, 16.0f),
    "cell 17 is column 1, row 1"
  );
  const UVRect uv17 = layout.cellUV(17);
  check(
    near(uv17.u0, 16.0f / 256.0f) && near(uv17.v0, 16.0f / 256.0f) &&
      near(uv17.u1, 32.0f / 256.0f) && near(uv17.v1, 32.0f / 256.0f),
    "UVs are normalized from the same pixel rectangle"
  );
  const RectF last = layout.cellRect(255);
  check(
    near(last.x, 240.0f) && near(last.y, 240.0f),
    "cell 255 is the bottom-right cell"
  );

  const SpriteSheetLayout padded = SpriteSheetLayout::Create(
    32, 20,
    {.frameWidth = 8, .frameHeight = 4, .marginX = 2, .marginY = 1,
     .spacingX = 1, .spacingY = 2}
  );
  check(padded.columns() == 3, "margins and spacing are taken into account for columns");
  check(padded.rows() == 3, "margins and spacing are taken into account for rows");
  const RectF paddedCell = padded.cellRect(4);
  check(
    near(paddedCell.x, 11.0f) && near(paddedCell.y, 7.0f),
    "cell (1,1) starts after margin plus stride"
  );

  const SpriteSheetLayout remainder = SpriteSheetLayout::Create(
    25, 17, {.frameWidth = 8, .frameHeight = 8}
  );
  check(remainder.columns() == 3 && remainder.rows() == 2, "partial cells are not counted");

  expectThrows<std::invalid_argument>(
    [] {
      (void)SpriteSheetLayout::Create(
        16, 16, {.frameWidth = 0, .frameHeight = 16}
      );
    },
    "zero frame width"
  );
  expectThrows<std::invalid_argument>(
    [] {
      (void)SpriteSheetLayout::Create(
        16, 16, {.frameWidth = 16, .frameHeight = 16, .marginX = 1}
      );
    },
    "margins leave no complete cell"
  );
  expectThrows<std::invalid_argument>(
    [] {
      (void)SpriteSheetLayout::Create(
        0, 16, {.frameWidth = 16, .frameHeight = 16}
      );
    },
    "zero texture width"
  );
  expectThrows<std::out_of_range>(
    [&] { (void)layout.cellUV(256); }, "cellUV rejects an invalid index"
  );
  expectThrows<std::invalid_argument>(
    [&] { SpriteSheet sheet(TextureHandle{}, {.frameWidth = 16, .frameHeight = 16}); },
    "SpriteSheet rejects a null texture"
  );

  if (gFailures != 0) {
    std::cerr << gFailures << " sprite sheet test(s) failed\n";
    return 1;
  }
  std::cout << "spritesheet_tests: all checks passed\n";
  return 0;
}
