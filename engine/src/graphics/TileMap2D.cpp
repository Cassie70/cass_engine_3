module;
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <typeindex>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>

module cass.engine.graphics.tilemap2d;

import cass.engine.graphics.detail.active_renderer;
import cass.engine.graphics.renderer2d;
import cass.engine.graphics.spritesheet;

namespace cass::engine {

namespace {

struct ObjectKey {
  std::type_index type = typeid(void);
  std::uint64_t id = 0;
  friend bool operator==(const ObjectKey &, const ObjectKey &) = default;
};

struct ObjectKeyHash {
  std::size_t operator()(const ObjectKey &key) const noexcept {
    const std::size_t a = key.type.hash_code();
    const std::size_t b = std::hash<std::uint64_t>{}(key.id);
    return a ^ (b + 0x9e3779b97f4a7c15ULL + (a << 6) + (a >> 2));
  }
};

[[nodiscard]] ObjectKey makeKey(const std::type_info &type, std::uint64_t id) {
  return {std::type_index(type), id};
}

void requireFinite(Vector2<float> value, const char *what) {
  if (!std::isfinite(value.x) || !std::isfinite(value.y)) {
    throw std::invalid_argument(std::string(what) + " must be finite.");
  }
}

[[nodiscard]] std::uint32_t wholePixels(float value, const char *what) {
  if (
    !std::isfinite(value) || value <= 0.0f || value != std::floor(value) ||
    value > static_cast<float>(std::numeric_limits<std::uint32_t>::max())
  ) {
    throw std::invalid_argument(
      std::string(what) + " must be a positive whole number of pixels."
    );
  }
  return static_cast<std::uint32_t>(value);
}

} // namespace

struct TileMap2D::Impl {
  enum class RecordKind {
    Static,
    Animated,
    NineSlice,
  };

  struct AnimationFrame {
    std::uint32_t cell = 0;
    double durationMs = 100.0;
  };

  struct Record {
    RecordKind kind = RecordKind::Static;
    std::uint32_t cell = 0;
    std::array<std::uint32_t, 9> nineCells{};
    std::vector<AnimationFrame> animation;
    double animationDurationMs = 0.0;
    bool loop = true;
  };

  struct Visual {
    std::uint64_t record = 0;
    Vector2<float> position{};
    Vector2<float> size{};
    std::uint32_t fixedCell = 0;
    bool hasFixedCell = false;
    std::uint32_t sourceCell = 0;
    const SpriteSheetLayout *layout = nullptr;
    UVRect cachedUV{};
  };

  struct Layer {
    ObjectKey key;
    MapLayerOptions options;
    std::vector<Visual> visuals;
  };

  VulkanTextureHandle texture;
  std::unordered_map<ObjectKey, std::uint64_t, ObjectKeyHash> recordIds;
  std::vector<Record> records{Record{}};
  std::vector<Layer> layers;
  std::vector<std::size_t> layerOrder;
  bool layerOrderDirty = true;
  std::unordered_map<std::uint32_t, SpriteSheetLayout> layouts;
  float tileSize = 0.0f;
  float defaultSourceCell = 0.0f;
  double elapsedMs = 0.0;

  [[nodiscard]] const SpriteSheetLayout &layoutFor(std::uint32_t sourceCell) {
    const auto found = layouts.find(sourceCell);
    if (found != layouts.end()) {
      return found->second;
    }
    SpriteSheetLayout layout = SpriteSheetLayout::Create(
      texture->width(), texture->height(),
      SpriteSheetGrid{
        .frameWidth = sourceCell,
        .frameHeight = sourceCell,
        .marginX = marginX,
        .marginY = marginY,
        .spacingX = spacingX,
        .spacingY = spacingY,
      }
    );
    return layouts.emplace(sourceCell, std::move(layout)).first->second;
  }

  std::uint32_t marginX = 0;
  std::uint32_t marginY = 0;
  std::uint32_t spacingX = 0;
  std::uint32_t spacingY = 0;

  [[nodiscard]] std::uint32_t sample(const Record &record) const {
    if (record.kind != RecordKind::Animated) {
      return record.cell;
    }
    double time = elapsedMs;
    if (record.loop && record.animationDurationMs > 0.0) {
      time = std::fmod(time, record.animationDurationMs);
    } else if (time >= record.animationDurationMs) {
      return record.animation.back().cell;
    }
    for (const AnimationFrame &frame : record.animation) {
      if (time < frame.durationMs) {
        return frame.cell;
      }
      time -= frame.durationMs;
    }
    return record.animation.back().cell;
  }

  void validateCells(
    std::span<const std::uint32_t> cells, std::uint32_t sourceCell
  ) {
    const SpriteSheetLayout &layout = layoutFor(sourceCell);
    for (const std::uint32_t cell : cells) {
      if (!layout.containsCell(cell)) {
        throw std::out_of_range(
          "TileMap2D cell is outside the sheet for that source cell size."
        );
      }
    }
  }

  void refreshLayerOrder() {
    layerOrder.resize(layers.size());
    for (std::size_t i = 0; i < layerOrder.size(); ++i) {
      layerOrder[i] = i;
    }
    std::stable_sort(
      layerOrder.begin(), layerOrder.end(), [&](std::size_t a, std::size_t b) {
        return layers[a].options.z < layers[b].options.z;
      }
    );
    layerOrderDirty = false;
  }
};

TileMap2D::TileMap2D(
  const std::filesystem::path &texturePath, float tileSize,
  TileMap2DOptions options
)
    : m_impl(std::make_unique<Impl>()) {
  if (!std::isfinite(tileSize) || tileSize <= 0.0f) {
    throw std::invalid_argument(
      "TileMap2D tileSize must be positive and finite."
    );
  }
  m_impl->tileSize = tileSize;
  m_impl->texture = detail::activeRenderer().loadTexture(
    texturePath, options.texture.filter, options.texture.wrap
  );
  m_impl->marginX = options.marginX;
  m_impl->marginY = options.marginY;
  m_impl->spacingX = options.spacingX;
  m_impl->spacingY = options.spacingY;

  std::uint32_t sourceCell = options.sourceCell;
  if (sourceCell == 0) {
    sourceCell = wholePixels(tileSize, "TileMap2D source cell");
  }
  m_impl->defaultSourceCell = static_cast<float>(sourceCell);
  const SpriteSheetLayout layout = SpriteSheetLayout::Create(
    m_impl->texture->width(), m_impl->texture->height(),
    SpriteSheetGrid{
      .frameWidth = sourceCell,
      .frameHeight = sourceCell,
      .marginX = options.marginX,
      .marginY = options.marginY,
      .spacingX = options.spacingX,
      .spacingY = options.spacingY,
    }
  );
  m_impl->layouts.emplace(sourceCell, layout);

  m_impl->layers.push_back(
    Impl::Layer{
      .key = {typeid(void), 0},
      .options = {},
    }
  );
}

TileMap2D::~TileMap2D() = default;
TileMap2D::TileMap2D(TileMap2D &&) noexcept = default;
TileMap2D &TileMap2D::operator=(TileMap2D &&) noexcept = default;

std::uint64_t
TileMap2D::requireRecord(const std::type_info &type, std::uint64_t id) {
  if (id == 0) {
    throw std::invalid_argument(
      "TileMap2D zero id is reserved for empty cells."
    );
  }
  const auto found = m_impl->recordIds.find(makeKey(type, id));
  if (found == m_impl->recordIds.end()) {
    throw std::out_of_range("TileMap2D referenced an undefined tile id.");
  }
  return found->second;
}

void TileMap2D::defineTileImpl(
  const std::type_info &type, std::uint64_t id, std::uint32_t cell
) {
  if (id == 0) {
    throw std::invalid_argument(
      "TileMap2D cannot define the zero tile id: it represents an empty cell."
    );
  }
  const auto sourceCell = static_cast<std::uint32_t>(m_impl->defaultSourceCell);
  const SpriteSheetLayout &layout = m_impl->layoutFor(sourceCell);
  if (!layout.containsCell(cell)) {
    throw std::out_of_range("TileMap2D tile cell is outside the sprite sheet.");
  }
  const ObjectKey key = makeKey(type, id);
  auto found = m_impl->recordIds.find(key);
  Impl::Record record{
    .kind = Impl::RecordKind::Static,
    .cell = cell,
  };
  if (found != m_impl->recordIds.end()) {
    m_impl->records[found->second] = record;
  } else {
    const std::uint64_t recordId = m_impl->records.size();
    m_impl->records.push_back(record);
    m_impl->recordIds.emplace(key, recordId);
  }
}

void TileMap2D::defineAnimationImpl(
  const std::type_info &type, std::uint64_t id, AnimationDesc animation
) {
  if (id == 0) {
    throw std::invalid_argument(
      "TileMap2D cannot define the zero tile id: it represents an empty cell."
    );
  }
  if (animation.frames.empty()) {
    throw std::invalid_argument(
      "TileMap2D animation needs at least one frame."
    );
  }
  if (animation.frameDuration <= std::chrono::milliseconds::zero()) {
    throw std::invalid_argument(
      "TileMap2D frame duration must be greater than zero."
    );
  }
  if (
    !animation.frameDurations.empty() &&
    animation.frameDurations.size() != animation.frames.size()
  ) {
    throw std::invalid_argument(
      "TileMap2D per-frame durations must match the frame count."
    );
  }
  const auto sourceCell = static_cast<std::uint32_t>(m_impl->defaultSourceCell);
  m_impl->validateCells(animation.frames, sourceCell);

  Impl::Record record{
    .kind = Impl::RecordKind::Animated,
    .loop = animation.loop,
  };
  for (std::size_t i = 0; i < animation.frames.size(); ++i) {
    const auto duration = animation.frameDurations.empty()
                            ? animation.frameDuration
                            : animation.frameDurations[i];
    if (duration <= std::chrono::milliseconds::zero()) {
      throw std::invalid_argument(
        "TileMap2D frame duration must be greater than zero."
      );
    }
    record.animation.push_back(
      Impl::AnimationFrame{
        .cell = animation.frames[i],
        .durationMs = static_cast<double>(duration.count()),
      }
    );
    record.animationDurationMs += static_cast<double>(duration.count());
  }

  const ObjectKey key = makeKey(type, id);
  const auto found = m_impl->recordIds.find(key);
  if (found != m_impl->recordIds.end()) {
    m_impl->records[found->second] = std::move(record);
  } else {
    const std::uint64_t recordId = m_impl->records.size();
    m_impl->records.push_back(std::move(record));
    m_impl->recordIds.emplace(key, recordId);
  }
}

void TileMap2D::defineNineSliceImpl(
  const std::type_info &type, std::uint64_t id,
  std::array<std::uint32_t, 9> cells
) {
  if (id == 0) {
    throw std::invalid_argument(
      "TileMap2D cannot define the zero tile id: it represents an empty cell."
    );
  }
  const auto sourceCell = static_cast<std::uint32_t>(m_impl->defaultSourceCell);
  m_impl->validateCells(cells, sourceCell);
  const ObjectKey key = makeKey(type, id);
  const auto found = m_impl->recordIds.find(key);
  Impl::Record record{
    .kind = Impl::RecordKind::NineSlice,
    .nineCells = cells,
  };
  if (found != m_impl->recordIds.end()) {
    m_impl->records[found->second] = record;
  } else {
    const std::uint64_t recordId = m_impl->records.size();
    m_impl->records.push_back(record);
    m_impl->recordIds.emplace(key, recordId);
  }
}

void TileMap2D::addLayerImpl(
  const std::type_info &type, std::uint64_t id, MapLayerOptions options
) {
  if (
    !std::isfinite(options.z) || !std::isfinite(options.origin.x) ||
    !std::isfinite(options.origin.y)
  ) {
    throw std::invalid_argument("TileMap2D layer z and origin must be finite.");
  }
  const ObjectKey key = makeKey(type, id);
  for (Impl::Layer &layer : m_impl->layers) {
    if (layer.key == key) {
      throw std::invalid_argument("TileMap2D layer was already added.");
    }
  }
  m_impl->layers.push_back(Impl::Layer{.key = key, .options = options});
  m_impl->layerOrderDirty = true;
}

void TileMap2D::clearVisualsImpl() {
  for (Impl::Layer &layer : m_impl->layers) {
    layer.visuals.clear();
  }
}

void TileMap2D::validateLevelPlacementImpl(
  const std::type_info &tileType, std::uint64_t tileId,
  const std::type_info &layerType, std::uint64_t layerId, bool rectangle
) {
  const std::uint64_t record = requireRecord(tileType, tileId);
  if (
    rectangle && m_impl->records[record].kind != Impl::RecordKind::NineSlice
  ) {
    throw std::invalid_argument(
      "TileMap2D rectangular level placements need a nine-slice tile."
    );
  }
  const ObjectKey layerKey = makeKey(layerType, layerId);
  for (const Impl::Layer &layer : m_impl->layers) {
    if (layer.key == layerKey) {
      return;
    }
  }
  throw std::out_of_range(
    "TileMap2D level placement uses a layer not defined by the map."
  );
}

void TileMap2D::addLevelTileImpl(
  const std::type_info &tileType, std::uint64_t tileId,
  const std::type_info &layerType, std::uint64_t layerId,
  Vector2<float> topLeft
) {
  const std::uint64_t record = requireRecord(tileType, tileId);
  const ObjectKey layerKey = makeKey(layerType, layerId);
  const auto sourceCell = static_cast<std::uint32_t>(m_impl->defaultSourceCell);
  const SpriteSheetLayout &layout = m_impl->layoutFor(sourceCell);
  const Impl::Record &def = m_impl->records[record];
  for (Impl::Layer &layer : m_impl->layers) {
    if (layer.key != layerKey) {
      continue;
    }
    Impl::Visual visual{
      .record = record,
      .position = topLeft - layer.options.origin,
      .size = {m_impl->tileSize, m_impl->tileSize},
      .sourceCell = sourceCell,
      .layout = &layout,
    };
    if (def.kind == Impl::RecordKind::Static) {
      visual.fixedCell = def.cell;
      visual.hasFixedCell = true;
      visual.cachedUV = layout.cellUV(def.cell);
    }
    layer.visuals.push_back(visual);
    return;
  }
  throw std::out_of_range("TileMap2D level layer disappeared while binding.");
}

void TileMap2D::addLevelRectImpl(
  const std::type_info &tileType, std::uint64_t tileId,
  const std::type_info &layerType, std::uint64_t layerId, PixelBox rect
) {
  const std::uint64_t record = requireRecord(tileType, tileId);
  const ObjectKey layerKey = makeKey(layerType, layerId);
  for (std::size_t index = 0; index < m_impl->layers.size(); ++index) {
    if (m_impl->layers[index].key != layerKey) {
      continue;
    }
    addNineSliceRectImpl(index, record, rect, 0.0f);
    return;
  }
  throw std::out_of_range("TileMap2D level layer disappeared while binding.");
}

void TileMap2D::addNineSliceRectImpl(
  std::size_t layerIndex, std::uint64_t record, PixelBox rect, float baseCell
) {
  const Impl::Record &definition = m_impl->records[record];
  if (definition.kind != Impl::RecordKind::NineSlice) {
    throw std::invalid_argument(
      "TileMap2D rectangular visuals need a nine-slice tile definition."
    );
  }
  if (
    !std::isfinite(rect.x) || !std::isfinite(rect.y) ||
    !std::isfinite(rect.width) || !std::isfinite(rect.height) ||
    rect.width <= 0.0f || rect.height <= 0.0f
  ) {
    throw std::invalid_argument(
      "TileMap2D nine-slice rectangle needs positive, finite dimensions."
    );
  }

  std::uint32_t sourceCell = 0;
  if (baseCell == 0.0f) {
    sourceCell = static_cast<std::uint32_t>(m_impl->defaultSourceCell);
  } else {
    sourceCell = wholePixels(baseCell, "TileMap2D baseCell");
  }
  m_impl->validateCells(definition.nineCells, sourceCell);

  const float width = rect.width;
  const float height = rect.height;
  const float sideW = std::min(m_impl->tileSize, width * 0.5f);
  const float middleW = width - 2.0f * sideW;
  const float sideH = std::min(m_impl->tileSize, height * 0.5f);
  const float middleH = height - 2.0f * sideH;
  const float xEdges[4] = {
    rect.x, rect.x + sideW, rect.x + sideW + middleW, rect.x + width
  };
  const float yEdges[4] = {
    rect.y, rect.y + sideH, rect.y + sideH + middleH, rect.y + height
  };
  const SpriteSheetLayout &layout = m_impl->layoutFor(sourceCell);
  Impl::Layer &layer = m_impl->layers[layerIndex];
  for (std::size_t row = 0; row < 3; ++row) {
    for (std::size_t column = 0; column < 3; ++column) {
      const float partWidth = xEdges[column + 1] - xEdges[column];
      const float partHeight = yEdges[row + 1] - yEdges[row];
      if (partWidth <= 0.0f || partHeight <= 0.0f) {
        continue;
      }
      const std::uint32_t cell = definition.nineCells[row * 3 + column];
      layer.visuals.push_back(
        Impl::Visual{
          .record = record,
          .position =
            {
              xEdges[column] - layer.options.origin.x,
              yEdges[row] - layer.options.origin.y,
            },
          .size = {partWidth, partHeight},
          .fixedCell = cell,
          .hasFixedCell = true,
          .sourceCell = sourceCell,
          .layout = &layout,
          .cachedUV = layout.cellUV(cell),
        }
      );
    }
  }
}

void TileMap2D::update(float deltaSeconds) {
  if (!std::isfinite(deltaSeconds) || deltaSeconds < 0.0f) {
    throw std::invalid_argument(
      "TileMap2D::update needs finite, non-negative seconds."
    );
  }
  const double deltaMs = static_cast<double>(deltaSeconds) * 1000.0;
  if (!std::isfinite(deltaMs) || !std::isfinite(m_impl->elapsedMs + deltaMs)) {
    throw std::invalid_argument("TileMap2D delta time is too large.");
  }
  m_impl->elapsedMs += deltaMs;
}

void TileMap2D::draw() {
  auto &renderer = detail::activeRenderer();
  if (m_impl->layerOrderDirty) {
    m_impl->refreshLayerOrder();
  }
  const std::uint32_t textureIndex = m_impl->texture->getBindlessIndex();

  for (const std::size_t layerIndex : m_impl->layerOrder) {
    const Impl::Layer &layer = m_impl->layers[layerIndex];
    for (const Impl::Visual &visual : layer.visuals) {
      UVRect uv;
      if (visual.hasFixedCell) {
        uv = visual.cachedUV;
      } else {
        const Impl::Record &record = m_impl->records[visual.record];
        const std::uint32_t cell = m_impl->sample(record);
        const SpriteSheetLayout &layout =
          visual.layout ? *visual.layout : m_impl->layoutFor(visual.sourceCell);
        uv = layout.cellUV(cell);
      }
      DrawInstanceData instance{};
      instance.pos = visual.position + layer.options.origin;
      instance.size = visual.size;
      instance.uvMin = {uv.u0, uv.v0};
      instance.uvMax = {uv.u1, uv.v1};
      instance.color = Color{1.0f, 1.0f, 1.0f, 1.0f};
      instance.pivot = {0.0f, 0.0f};
      instance.textureIndex = textureIndex;
      instance.mode = static_cast<std::uint32_t>(RenderMode::Sprite);
      renderer.submitInstance(instance, layer.options.z);
    }
  }
}

Vector2<float> TileMap2D::tileSize() const noexcept {
  return {m_impl->tileSize, m_impl->tileSize};
}

float TileMap2D::pixelsPerSourceCell() const noexcept {
  return m_impl->defaultSourceCell;
}

double TileMap2D::elapsedMs() const noexcept { return m_impl->elapsedMs; }

} // namespace cass::engine
