module;
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <stdexcept>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>

export module cass.engine.graphics.tilemap2d;

export import cass.engine.core.geometry;
export import cass.engine.graphics.animated_sprite;
export import cass.engine.graphics.resources;
export import cass.engine.graphics.types;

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
  Vec2 origin{0.0f, 0.0f};
};

/// A map owns its texture, tile catalogue, layers, animation clock and cached
/// collider geometry. Tile and layer ids are enums; their type and value are
/// both part of their identity, so unrelated enum types cannot collide.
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
    defineTileImpl(
      typeid(TileId), enumCode(tile), sourceCellIndex
    );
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

  template <typename LayerId>
    requires std::is_enum_v<LayerId>
  void useLayer(LayerId layer) {
    useLayerImpl(typeid(LayerId), enumCode(layer));
  }

  template <typename TileId>
    requires std::is_enum_v<TileId>
  void add(TileId tile, Vec2 topLeft) {
    addTileImpl(typeid(TileId), enumCode(tile), topLeft, false);
  }

  template <typename TileId>
    requires std::is_enum_v<TileId>
  void addGrid(
    std::uint32_t columns, std::uint32_t rows, std::span<const TileId> cells
  ) {
    std::vector<std::uint64_t> ids;
    ids.reserve(cells.size());
    for (const TileId tile : cells) {
      const std::uint64_t code = enumCode(tile);
      ids.push_back(code == 0 ? 0 : requireRecord(typeid(TileId), code));
    }
    addGridImpl(columns, rows, std::move(ids));
  }

  /// Adds a stretched nine-slice. A typed `defineNineSlice` must have declared
  /// the nine source cells. `baseCell` is their source-atlas cell size; zero
  /// uses the map's default source grid.
  template <typename TileId>
    requires std::is_enum_v<TileId>
  void addNineSliceRect(TileId tile, PixelBox rect, float baseCell = 0.0f) {
    addNineSliceRectImpl(
      requireRecord(typeid(TileId), enumCode(tile)), rect, baseCell
    );
  }

  /// Pixel-space boxes for the named tile, valid until this map is mutated.
  /// Rectangles of the same nine-slice and adjacent grid cells are merged.
  template <typename TileId>
    requires std::is_enum_v<TileId>
  [[nodiscard]] std::span<const PixelBox> colliders(TileId tile) {
    return collidersImpl(requireRecord(typeid(TileId), enumCode(tile)));
  }

  void update(float deltaSeconds);
  void draw();

  [[nodiscard]] Vec2 tileSize() const noexcept;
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
  void useLayerImpl(const std::type_info &type, std::uint64_t id);
  void addTileImpl(
    const std::type_info &type, std::uint64_t id, Vec2 topLeft,
    bool collision
  );
  void addGridImpl(
    std::uint32_t columns, std::uint32_t rows,
    std::vector<std::uint64_t> records
  );
  void addNineSliceRectImpl(
    std::uint64_t record, PixelBox rect, float baseCell
  );
  [[nodiscard]] std::span<const PixelBox> collidersImpl(std::uint64_t record);
};

} // namespace cass::engine
