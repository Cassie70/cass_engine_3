module;
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <type_traits>
#include <typeinfo>
#include <utility>

export module cass.engine.graphics.tilemap2d;

export import cass.engine.core.geometry;
export import cass.engine.graphics.animated_sprite;
export import cass.engine.graphics.resources;
export import cass.engine.graphics.types;
export import cass.engine.world.level2d;

export namespace cass::engine {

struct TileMap2DOptions {
  /// Source-atlas cell size. Zero derives it from the world tile size.
  std::uint32_t sourceCell = 0;
  std::uint32_t marginX = 0;
  std::uint32_t marginY = 0;
  std::uint32_t spacingX = 0;
  std::uint32_t spacingY = 0;
  TextureOptions texture;
};

struct MapLayerOptions {
  float z = 0.0f;
  Vector2<float> origin{0.0f, 0.0f};
};

/// A map owns its texture, tile catalogue, render layers and animation clock.
/// It is a render-side consumer: geometry comes from a `Level2D`, while tiles
/// here only describe appearance. Tile and layer ids are enums; their type and
/// value are both part of their identity, so unrelated enum types cannot
/// collide. The map does not store or derive collision geometry.
///
/// `tileSize` is measured in render-world pixels. Source cells are measured in
/// texture pixels. Nine-slice corners keep one world tile of thickness and the
/// edge/centre spans stretch to fill the requested rectangle.
class TileMap2D {
public:
  TileMap2D(
    const std::filesystem::path &texturePath, float tileSize,
    TileMap2DOptions options = {}
  );
  ~TileMap2D();

  TileMap2D(const TileMap2D &) = delete;
  TileMap2D &operator=(const TileMap2D &) = delete;
  TileMap2D(TileMap2D &&) noexcept;
  TileMap2D &operator=(TileMap2D &&) noexcept;

  template <typename TileId>
    requires std::is_enum_v<TileId>
  void defineTile(TileId tile, std::uint32_t sourceCellIndex) {
    defineTileImpl(typeid(TileId), enumCode(tile), sourceCellIndex);
  }

  template <typename TileId>
    requires std::is_enum_v<TileId>
  void defineAnimation(TileId tile, AnimationDesc animation) {
    defineAnimationImpl(typeid(TileId), enumCode(tile), std::move(animation));
  }

  template <typename TileId>
    requires std::is_enum_v<TileId>
  void defineNineSlice(TileId tile, std::array<std::uint32_t, 9> cells) {
    defineNineSliceImpl(typeid(TileId), enumCode(tile), cells);
  }

  template <typename LayerId>
    requires std::is_enum_v<LayerId>
  void addLayer(LayerId layer, MapLayerOptions options = {}) {
    addLayerImpl(typeid(LayerId), enumCode(layer), options);
  }

  /// Rebuilds this map's render visuals from the level's placements. The map
  /// keeps supplying appearance (tile catalogue, nine-slice style and layer
  /// z); it never adds the level's solids to a physics world by itself.
  ///
  /// Every layer used by a placement and every referenced tile must already
  /// be defined here. `Rect` placements require a tile defined with
  /// `defineNineSlice`.
  template <typename TileId, typename LayerId>
  void useLevel(const Level2D<TileId, LayerId> &level) {
    for (const auto &placement : level.placements()) {
      validateLevelPlacementImpl(
        typeid(TileId), enumCode(placement.tile), typeid(LayerId),
        enumCode(placement.layer), placement.kind == LevelPlacementKind::Rect
      );
    }
    clearVisualsImpl();
    for (const auto &placement : level.placements()) {
      const std::uint64_t tile = enumCode(placement.tile);
      const std::uint64_t layer = enumCode(placement.layer);
      if (placement.kind == LevelPlacementKind::Rect) {
        addLevelRectImpl(
          typeid(TileId), tile, typeid(LayerId), layer, placement.bounds
        );
      } else {
        addLevelTileImpl(
          typeid(TileId), tile, typeid(LayerId), layer,
          {placement.bounds.x, placement.bounds.y}
        );
      }
    }
  }

  void update(float deltaSeconds);
  void draw();

  [[nodiscard]] Vector2<float> tileSize() const noexcept;
  [[nodiscard]] float pixelsPerSourceCell() const noexcept;
  [[nodiscard]] double elapsedMs() const noexcept;

private:
  struct Impl;
  std::unique_ptr<Impl> m_impl;

  template <typename Id> static std::uint64_t enumCode(Id id) {
    using Underlying = std::underlying_type_t<Id>;
    const Underlying raw = static_cast<Underlying>(id);
    if constexpr (std::is_signed_v<Underlying>) {
      if (raw < 0) {
        throw std::out_of_range("TileMap2D ids must be non-negative.");
      }
    }
    return static_cast<std::uint64_t>(raw);
  }

  [[nodiscard]] std::uint64_t
  requireRecord(const std::type_info &type, std::uint64_t id);
  void defineTileImpl(
    const std::type_info &type, std::uint64_t id, std::uint32_t cell
  );
  void defineAnimationImpl(
    const std::type_info &type, std::uint64_t id, AnimationDesc animation
  );
  void defineNineSliceImpl(
    const std::type_info &type, std::uint64_t id,
    std::array<std::uint32_t, 9> cells
  );
  void addLayerImpl(
    const std::type_info &type, std::uint64_t id, MapLayerOptions options
  );
  void clearVisualsImpl();
  void validateLevelPlacementImpl(
    const std::type_info &tileType, std::uint64_t tileId,
    const std::type_info &layerType, std::uint64_t layerId, bool rectangle
  );
  void addLevelTileImpl(
    const std::type_info &tileType, std::uint64_t tileId,
    const std::type_info &layerType, std::uint64_t layerId,
    Vector2<float> topLeft
  );
  void addLevelRectImpl(
    const std::type_info &tileType, std::uint64_t tileId,
    const std::type_info &layerType, std::uint64_t layerId, PixelBox bounds
  );
  void addNineSliceRectImpl(
    std::size_t layerIndex, std::uint64_t record, PixelBox rect, float baseCell
  );
};

} // namespace cass::engine
