module;
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <vector>

export module cass.engine.world.level2d;

export import cass.engine.core.geometry;
export import cass.engine.graphics.types;

export namespace cass::engine {

enum class LevelPlacementKind {
  Tile,
  Rect,
};

/// One render-world placement declared by a level. `bounds` is the full
/// rectangle for `Rect` placements; for `Tile` placements only `x` and `y`
/// (the top-left corner) are used and the renderer supplies the tile size.
template <typename TileId, typename LayerId> struct LevelPlacement2D {
  TileId tile{};
  LayerId layer{};
  LevelPlacementKind kind = LevelPlacementKind::Tile;
  PixelBox bounds{};
};

/// The single authoring source for static level layout. Coordinates are
/// render-world pixels with Y pointing down. A placement describes what the
/// renderer may draw; only `solids()` describes collision geometry. A solid
/// tile declares both views of the same rectangle in one operation.
///
/// The level does not depend on a tilemap, a renderer, or a physics world.
/// Consumers copy the snapshots they need when constructing their own state.
template <typename TileId, typename LayerId> class Level2D {
  static_assert(std::is_enum_v<TileId>, "Level2D TileId must be an enum.");
  static_assert(std::is_enum_v<LayerId>, "Level2D LayerId must be an enum.");

public:
  using Placement = LevelPlacement2D<TileId, LayerId>;

  void addLayer(LayerId layer) {
    const std::uint64_t value = layerValue(layer);
    for (const LayerId existing : m_layers) {
      if (layerValue(existing) == value) {
        throw std::invalid_argument("Level2D layer was already added.");
      }
    }
    m_layers.push_back(layer);
  }

  void useLayer(LayerId layer) {
    const std::uint64_t value = layerValue(layer);
    for (std::size_t index = 0; index < m_layers.size(); ++index) {
      if (layerValue(m_layers[index]) == value) {
        m_activeLayer = index;
        m_hasActiveLayer = true;
        return;
      }
    }
    throw std::out_of_range("Level2D::useLayer received an undefined layer.");
  }

  /// Declares one ordinary tile at its top-left pixel position.
  void add(TileId tile, Vector2<float> topLeft) {
    (void)tileValue(tile);
    requireFinite(topLeft);
    requireActiveLayer();
    m_placements.push_back(
      Placement{
        .tile = tile,
        .layer = m_layers[m_activeLayer],
        .kind = LevelPlacementKind::Tile,
        .bounds = {.x = topLeft.x, .y = topLeft.y},
      }
    );
  }

  /// Declares a render-only rectangle. The tile must be defined in the map as
  /// a nine-slice by the time the level is bound to that map.
  void addRect(TileId tile, PixelBox bounds) {
    (void)tileValue(tile);
    requireRect(bounds);
    requireActiveLayer();
    pushRect(tile, bounds);
  }

  /// Declares a tile rectangle and the matching solid rectangle together.
  void addSolid(TileId tile, PixelBox bounds) {
    addRect(tile, bounds);
    m_solids.push_back(bounds);
  }

  /// Declares collision geometry with no visual placement.
  void addSolid(PixelBox bounds) {
    requireRect(bounds);
    m_solids.push_back(bounds);
  }

  [[nodiscard]] std::span<const Placement> placements() const noexcept {
    return m_placements;
  }

  [[nodiscard]] std::span<const PixelBox> solids() const noexcept {
    return m_solids;
  }

  [[nodiscard]] std::span<const LayerId> layers() const noexcept {
    return m_layers;
  }

private:
  std::vector<LayerId> m_layers;
  std::vector<Placement> m_placements;
  std::vector<PixelBox> m_solids;
  std::size_t m_activeLayer = 0;
  bool m_hasActiveLayer = false;

  static std::uint64_t layerValue(LayerId id) {
    using Underlying = std::underlying_type_t<LayerId>;
    const Underlying raw = static_cast<Underlying>(id);
    if constexpr (std::is_signed_v<Underlying>) {
      if (raw < 0) {
        throw std::out_of_range("Level2D layer ids must be non-negative.");
      }
    }
    return static_cast<std::uint64_t>(raw);
  }

  static std::uint64_t tileValue(TileId id) {
    using Underlying = std::underlying_type_t<TileId>;
    const Underlying raw = static_cast<Underlying>(id);
    if constexpr (std::is_signed_v<Underlying>) {
      if (raw < 0) {
        throw std::out_of_range("Level2D tile ids must be non-negative.");
      }
    }
    const auto value = static_cast<std::uint64_t>(raw);
    if (value == 0) {
      throw std::invalid_argument(
        "Level2D tile ids cannot be zero; zero is reserved for empty cells."
      );
    }
    return value;
  }

  static void requireFinite(Vector2<float> value) {
    if (!std::isfinite(value.x) || !std::isfinite(value.y)) {
      throw std::invalid_argument("Level2D values must be finite.");
    }
  }

  static void requireRect(PixelBox bounds) {
    if (
      !std::isfinite(bounds.x) || !std::isfinite(bounds.y) ||
      !std::isfinite(bounds.width) || !std::isfinite(bounds.height) ||
      bounds.width <= 0.0f || bounds.height <= 0.0f
    ) {
      throw std::invalid_argument(
        "Level2D rectangles need finite coordinates and positive dimensions."
      );
    }
  }

  void requireActiveLayer() const {
    if (!m_hasActiveLayer) {
      throw std::logic_error(
        "Level2D needs an explicit useLayer before adding placements."
      );
    }
  }

  void pushRect(TileId tile, PixelBox bounds) {
    m_placements.push_back(
      Placement{
        .tile = tile,
        .layer = m_layers[m_activeLayer],
        .kind = LevelPlacementKind::Rect,
        .bounds = bounds,
      }
    );
  }
};

} // namespace cass::engine
