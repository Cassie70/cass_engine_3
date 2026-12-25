module;
#include <cstdint>
#include <stdexcept>
#include <utility>

export module cass.engine.graphics.spritesheet;

export import cass.engine.graphics.types;
export import cass.engine.graphics.vulkan.texture;

export namespace cass::engine {

/// Uniform grid description for a sprite/tilesheet. All measurements are in
/// pixels of the source texture. The same grid is shared by SpriteAnimator and
/// the tile system.
struct SpriteSheetGrid {
  uint32_t frameWidth = 0;
  uint32_t frameHeight = 0;
  uint32_t marginX = 0;
  uint32_t marginY = 0;
  uint32_t spacingX = 0;
  uint32_t spacingY = 0;

  friend bool operator==(const SpriteSheetGrid &, const SpriteSheetGrid &) =
    default;
};

/// Pure geometry of a uniform sprite sheet: texture dimensions plus a grid.
/// It does not own a GPU texture, so layout rules can be tested in isolation.
class SpriteSheetLayout {
public:
  static SpriteSheetLayout
  Create(uint32_t textureWidth, uint32_t textureHeight, SpriteSheetGrid grid) {
    if (textureWidth == 0 || textureHeight == 0) {
      throw std::invalid_argument(
        "SpriteSheetLayout texture dimensions must be non-zero."
      );
    }
    if (grid.frameWidth == 0 || grid.frameHeight == 0) {
      throw std::invalid_argument(
        "SpriteSheetGrid frame dimensions must be non-zero."
      );
    }

    const uint64_t requiredWidth =
      2ULL * grid.marginX + grid.frameWidth;
    const uint64_t requiredHeight =
      2ULL * grid.marginY + grid.frameHeight;
    if (requiredWidth > textureWidth || requiredHeight > textureHeight) {
      throw std::invalid_argument(
        "SpriteSheetGrid margins leave no complete frame in the texture."
      );
    }

    const uint64_t innerWidth = textureWidth - 2ULL * grid.marginX;
    const uint64_t innerHeight = textureHeight - 2ULL * grid.marginY;
    const uint64_t stepX = static_cast<uint64_t>(grid.frameWidth) + grid.spacingX;
    const uint64_t stepY =
      static_cast<uint64_t>(grid.frameHeight) + grid.spacingY;
    const uint64_t columns = (innerWidth + grid.spacingX) / stepX;
    const uint64_t rows = (innerHeight + grid.spacingY) / stepY;
    if (
      columns == 0 || rows == 0 ||
      columns > UINT32_MAX || rows > UINT32_MAX ||
      columns * rows > UINT32_MAX
    ) {
      throw std::invalid_argument(
        "SpriteSheetGrid does not describe a usable set of cells."
      );
    }

    return SpriteSheetLayout(
      textureWidth, textureHeight, grid, static_cast<uint32_t>(columns),
      static_cast<uint32_t>(rows)
    );
  }

  [[nodiscard]] uint32_t textureWidth() const noexcept {
    return m_textureWidth;
  }
  [[nodiscard]] uint32_t textureHeight() const noexcept {
    return m_textureHeight;
  }
  [[nodiscard]] const SpriteSheetGrid &grid() const noexcept { return m_grid; }
  [[nodiscard]] uint32_t columns() const noexcept { return m_columns; }
  [[nodiscard]] uint32_t rows() const noexcept { return m_rows; }
  [[nodiscard]] uint32_t cellCount() const noexcept { return m_cellCount; }

  [[nodiscard]] bool containsCell(uint32_t index) const noexcept {
    return index < m_cellCount;
  }

  /// Pixel rectangle of a row-major cell (left to right, top to bottom).
  /// @throws std::out_of_range when the cell does not exist in this grid.
  [[nodiscard]] RectF cellRect(uint32_t index) const {
    if (!containsCell(index)) {
      throw std::out_of_range(
        "SpriteSheetLayout cell index is outside the grid."
      );
    }
    const uint32_t column = index % m_columns;
    const uint32_t row = index / m_columns;
    const uint64_t x =
      m_grid.marginX +
      static_cast<uint64_t>(column) *
        (static_cast<uint64_t>(m_grid.frameWidth) + m_grid.spacingX);
    const uint64_t y =
      m_grid.marginY +
      static_cast<uint64_t>(row) *
        (static_cast<uint64_t>(m_grid.frameHeight) + m_grid.spacingY);
    return RectF{
      static_cast<float>(x),
      static_cast<float>(y),
      static_cast<float>(m_grid.frameWidth),
      static_cast<float>(m_grid.frameHeight),
    };
  }

  /// Normalized UV rectangle of a cell. Uses the same pixel-to-UV convention
  /// as the rest of the renderer.
  /// @throws std::out_of_range when the cell does not exist in this grid.
  [[nodiscard]] UVRect cellUV(uint32_t index) const {
    const RectF rect = cellRect(index);
    return UVRect::FromPixels(
      rect.x, rect.y, rect.width, rect.height,
      static_cast<float>(m_textureWidth),
      static_cast<float>(m_textureHeight)
    );
  }

  friend bool operator==(
    const SpriteSheetLayout &, const SpriteSheetLayout &
  ) = default;

private:
  SpriteSheetLayout(
    uint32_t textureWidth, uint32_t textureHeight, SpriteSheetGrid grid,
    uint32_t columns, uint32_t rows
  )
      : m_textureWidth(textureWidth), m_textureHeight(textureHeight),
        m_grid(grid), m_columns(columns), m_rows(rows),
        m_cellCount(columns * rows) {}

  uint32_t m_textureWidth = 0;
  uint32_t m_textureHeight = 0;
  SpriteSheetGrid m_grid{};
  uint32_t m_columns = 0;
  uint32_t m_rows = 0;
  uint32_t m_cellCount = 0;
};

/// A texture plus the uniform grid used to slice it into cells.
class SpriteSheet {
public:
  SpriteSheet(TextureHandle texture, SpriteSheetGrid grid)
      : m_texture(std::move(texture)), m_layout(makeLayout(m_texture, grid)) {}

  [[nodiscard]] const TextureHandle &texture() const noexcept {
    return m_texture;
  }
  [[nodiscard]] const SpriteSheetLayout &layout() const noexcept {
    return m_layout;
  }
  [[nodiscard]] uint32_t columns() const noexcept {
    return m_layout.columns();
  }
  [[nodiscard]] uint32_t rows() const noexcept { return m_layout.rows(); }
  [[nodiscard]] uint32_t cellCount() const noexcept {
    return m_layout.cellCount();
  }
  [[nodiscard]] UVRect cellUV(uint32_t index) const {
    return m_layout.cellUV(index);
  }

private:
  static SpriteSheetLayout
  makeLayout(const TextureHandle &texture, SpriteSheetGrid grid) {
    if (!texture) {
      throw std::invalid_argument(
        "SpriteSheet requires a loaded texture."
      );
    }
    return SpriteSheetLayout::Create(
      texture->getWidth(), texture->getHeight(), grid
    );
  }

  TextureHandle m_texture;
  SpriteSheetLayout m_layout;
};

} // namespace cass::engine
