module;
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

module cass.engine.ui;

import cass.engine.graphics.detail.active_renderer;
import cass.engine.graphics.drawables;
import cass.engine.graphics.render;
import cass.engine.graphics.resources;
import cass.engine.graphics.renderer2d;

namespace cass::engine {

namespace {

struct ThemeState {
  UITheme theme{};
  bool hasTheme = false;
};

struct Node {
  enum class Kind {
    Root,
    Column,
    Row,
    Text,
    Spacer,
  };

  Kind kind = Kind::Root;
  ContainerOptions options{};
  SizeRule spacerWidth{};
  SizeRule spacerHeight{};
  std::size_t textOffset = 0;
  std::size_t textLength = 0;
  FontHandle font{};
  float fontSize = 18.0f;
  uint32_t textColor = 0xE8EDF5FF;
  Vec2 measured{};
  RectF rect{};
  std::size_t firstChild = 0;
  std::size_t lastChild = 0;
  std::size_t nextSibling = 0;
};

struct UIState {
  ThemeState theme{};
  bool active = false;
  bool initialized = false;
  std::vector<Node> nodes;
  std::vector<std::size_t> stack;
  std::string textArena;
  Vec2 viewport{};

  void reset() {
    nodes.clear();
    stack.clear();
    textArena.clear();
    nodes.push_back(Node{.kind = Node::Kind::Root});
    nodes[0].options.width = SizeRule::Fill();
    nodes[0].options.height = SizeRule::Fill();
    nodes[0].options.gap = 0.0f;
    nodes[0].options.padding = 0.0f;
    nodes[0].options.crossAlign = CrossAlign::Start;
    stack.push_back(0);
    initialized = true;
  }

  ~UIState() { nodes.clear(); }
};

UIState &state() {
  static thread_local UIState s;
  return s;
}

float positiveOrZero(float value, const char *name) {
  if (!std::isfinite(value) || value < 0.0f) {
    throw std::invalid_argument(
      std::string("UI ") + name + " must be finite and non-negative."
    );
  }
  return value;
}

[[nodiscard]] float resolveRule(
  const SizeRule &rule, float available, float content
) {
  if (!std::isfinite(available)) {
    available = 0.0f;
  }
  switch (rule.mode) {
    case SizeRule::Mode::Fixed:
      return std::max(0.0f, rule.value);
    case SizeRule::Mode::Fill:
      return std::max(0.0f, available);
    case SizeRule::Mode::Hug:
      return std::max(0.0f, content);
  }
  return content;
}

[[nodiscard]] bool isContainer(Node::Kind kind) {
  return kind == Node::Kind::Root || kind == Node::Kind::Column ||
         kind == Node::Kind::Row;
}

[[nodiscard]] bool isRow(Node::Kind kind) {
  return kind == Node::Kind::Row;
}

void validateRule(const SizeRule &rule, const char *name) {
  if (!std::isfinite(rule.value)) {
    throw std::invalid_argument(
      std::string("UI ") + name + " must be finite."
    );
  }
  if (rule.mode == SizeRule::Mode::Fixed && rule.value < 0.0f) {
    throw std::invalid_argument(
      std::string("UI ") + name + " cannot be negative."
    );
  }
}

void validateOptions(const ContainerOptions &options) {
  positiveOrZero(options.padding, "padding");
  positiveOrZero(options.gap, "gap");
  positiveOrZero(options.borderWidth, "border width");
  positiveOrZero(options.cornerRadius, "corner radius");
  validateRule(options.width, "width");
  validateRule(options.height, "height");
}

void ensureFont(UIState &ui) {
  if (!ui.theme.theme.font) {
    ui.theme.theme.font = Font2D::systemDefault().handle();
  }
  if (ui.theme.theme.fontSize <= 0.0f ||
      !std::isfinite(ui.theme.theme.fontSize)) {
    throw std::invalid_argument("UI theme font size must be positive.");
  }
}

[[nodiscard]] bool flexesOnMain(const Node &node, bool row) {
  if (row) {
    if (node.kind == Node::Kind::Spacer &&
        node.spacerWidth.mode == SizeRule::Mode::Hug &&
        node.spacerHeight.mode == SizeRule::Mode::Hug) {
      return true;
    }
    return node.options.width.mode == SizeRule::Mode::Fill;
  }
  if (node.kind == Node::Kind::Spacer &&
      node.spacerWidth.mode == SizeRule::Mode::Hug &&
      node.spacerHeight.mode == SizeRule::Mode::Hug) {
    return true;
  }
  return node.options.height.mode == SizeRule::Mode::Fill;
}

void measure(UIState &ui, std::size_t index, float availableW, float availableH);

void measureContainer(
  UIState &ui, std::size_t index, float availableW, float availableH
) {
  Node &node = ui.nodes[index];
  const ContainerOptions &options = node.options;
  const bool row = isRow(node.kind);
  const float pad = options.padding;
  const float gap = options.gap;

  const bool widthKnown = options.width.mode != SizeRule::Mode::Hug;
  const bool heightKnown = options.height.mode != SizeRule::Mode::Hug;
  const float outerW =
    widthKnown ? resolveRule(options.width, availableW, 0.0f) : availableW;
  const float outerH =
    heightKnown ? resolveRule(options.height, availableH, 0.0f) : availableH;
  const float innerW = std::max(0.0f, outerW - 2.0f * pad);
  const float innerH = std::max(0.0f, outerH - 2.0f * pad);

  // First pass: natural content size. Flex children in a hugged main axis
  // collapse to zero because there is no spare space to distribute yet.
  std::size_t childCount = 0;
  float contentMain = 0.0f;
  float contentCross = 0.0f;
  for (std::size_t child = node.firstChild; child != 0;
       child = ui.nodes[child].nextSibling) {
    ++childCount;
    const float childAvailableW = row ? (widthKnown ? innerW : 0.0f) : innerW;
    const float childAvailableH =
      row ? innerH : (heightKnown ? innerH : 0.0f);
    measure(ui, child, childAvailableW, childAvailableH);
    const Node &childNode = ui.nodes[child];
    if (row) {
      contentMain += childNode.measured.x;
      contentCross = std::max(contentCross, childNode.measured.y);
    } else {
      contentMain += childNode.measured.y;
      contentCross = std::max(contentCross, childNode.measured.x);
    }
  }
  const float gaps = childCount > 1 ? gap * static_cast<float>(childCount - 1) : 0.0f;
  const float naturalW = (row ? contentMain : contentCross) + gaps + 2.0f * pad;
  const float naturalH = (row ? contentCross : contentMain) + gaps + 2.0f * pad;

  const float finalW =
    widthKnown ? outerW : std::max(0.0f, naturalW);
  const float finalH =
    heightKnown ? outerH : std::max(0.0f, naturalH);
  node.measured = {finalW, finalH};
  const float finalInnerW = std::max(0.0f, finalW - 2.0f * pad);
  const float finalInnerH = std::max(0.0f, finalH - 2.0f * pad);

  // Second pass: give remaining main-axis space to flex children. All other
  // children retain their measured size.
  float usedMain = childCount > 1 ? gap * static_cast<float>(childCount - 1) : 0.0f;
  std::size_t flexCount = 0;
  for (std::size_t child = node.firstChild; child != 0;
       child = ui.nodes[child].nextSibling) {
    if (flexesOnMain(ui.nodes[child], row)) {
      ++flexCount;
      continue;
    }
    measure(ui, child, finalInnerW, finalInnerH);
    usedMain += row ? ui.nodes[child].measured.x : ui.nodes[child].measured.y;
  }

  const float availableMain = row ? finalInnerW : finalInnerH;
  const float remaining = std::max(0.0f, availableMain - usedMain);
  if (flexCount > 0) {
    const float each = remaining / static_cast<float>(flexCount);
    float distributed = 0.0f;
    std::size_t flexIndex = 0;
    for (std::size_t child = node.firstChild; child != 0;
         child = ui.nodes[child].nextSibling) {
      if (!flexesOnMain(ui.nodes[child], row)) {
        continue;
      }
      const float allocation =
        flexIndex + 1 == flexCount ? remaining - distributed : each;
      ++flexIndex;
      distributed += allocation;
      measure(
        ui, child, row ? allocation : finalInnerW,
        row ? finalInnerH : allocation
      );
      Node &flexNode = ui.nodes[child];
      if (row) {
        flexNode.measured.x = allocation;
      } else {
        flexNode.measured.y = allocation;
      }
    }
  }
}

void measure(
  UIState &ui, std::size_t index, float availableW, float availableH
) {
  Node &node = ui.nodes[index];
  switch (node.kind) {
    case Node::Kind::Text: {
      if (!node.font) {
        throw std::logic_error("UI label has no font.");
      }
      const Vec2 natural =
        node.font->measureText(
          std::string_view(ui.textArena).substr(node.textOffset, node.textLength),
          node.fontSize
        );
      node.measured = {
        std::max(0.0f, natural.x),
        std::max(0.0f, natural.y),
      };
      return;
    }
    case Node::Kind::Spacer:
      node.measured = {
        resolveRule(node.spacerWidth, availableW, 0.0f),
        resolveRule(node.spacerHeight, availableH, 0.0f),
      };
      return;
    case Node::Kind::Root:
    case Node::Kind::Column:
    case Node::Kind::Row:
      measureContainer(ui, index, availableW, availableH);
      return;
  }
}

void arrange(UIState &ui, std::size_t index, float x, float y) {
  Node &node = ui.nodes[index];
  node.rect = RectF{x, y, node.measured.x, node.measured.y};
  if (!isContainer(node.kind)) {
    return;
  }

  const bool row = isRow(node.kind);
  const float pad = node.options.padding;
  const float innerWidth = std::max(0.0f, node.measured.x - 2.0f * pad);
  const float innerHeight = std::max(0.0f, node.measured.y - 2.0f * pad);
  float cursor = 0.0f;
  for (std::size_t child = node.firstChild; child != 0;
       child = ui.nodes[child].nextSibling) {
    Node &childNode = ui.nodes[child];
    float childX = x + pad;
    float childY = y + pad;
    if (row) {
      childX += cursor;
      const float slack = std::max(0.0f, innerHeight - childNode.measured.y);
      if (node.options.crossAlign == CrossAlign::Center) {
        childY += slack * 0.5f;
      } else if (node.options.crossAlign == CrossAlign::End) {
        childY += slack;
      }
      cursor += childNode.measured.x + node.options.gap;
    } else {
      childY += cursor;
      const float slack = std::max(0.0f, innerWidth - childNode.measured.x);
      if (node.options.crossAlign == CrossAlign::Center) {
        childX += slack * 0.5f;
      } else if (node.options.crossAlign == CrossAlign::End) {
        childX += slack;
      }
      cursor += childNode.measured.y + node.options.gap;
    }
    arrange(ui, child, childX, childY);
  }
}

void draw(UIState &ui, std::size_t index) {
  const Node &node = ui.nodes[index];
  if (isContainer(node.kind)) {
    const uint32_t background = node.options.background;
    const uint32_t border = node.options.borderColor;
    if ((background & 0xFFu) != 0 || (node.options.borderWidth > 0.0f && (border & 0xFFu) != 0)) {
      Render::Rectangle(
        RectangleProperties{
          .position = {node.rect.x, node.rect.y},
          .size = {node.rect.width, node.rect.height},
          .color = background,
          .borderColor = border,
          .borderWidth = node.options.borderWidth,
          .cornerRadius = node.options.cornerRadius,
        }
      );
    }
  } else if (node.kind == Node::Kind::Text) {
    Render::Text(
      TextProperties{
        .font = node.font,
        .text = std::string_view(ui.textArena).substr(node.textOffset, node.textLength),
        .position = {node.rect.x, node.rect.y},
        .fontSize = node.fontSize,
        .color = node.textColor,
      }
    );
  }
  for (std::size_t child = node.firstChild; child != 0;
       child = ui.nodes[child].nextSibling) {
    draw(ui, child);
  }
}

void addNode(UIState &ui, Node::Kind kind, const ContainerOptions &options) {
  const std::size_t id = ui.nodes.size();
  ui.nodes.push_back(Node{.kind = kind, .options = options});
  Node &parent = ui.nodes[ui.stack.back()];
  if (parent.lastChild == 0) {
    parent.firstChild = id;
  } else {
    ui.nodes[parent.lastChild].nextSibling = id;
  }
  parent.lastChild = id;
  ui.stack.push_back(id);
}

[[nodiscard]] ContainerOptions normalize(
  const ContainerOptions &input, bool column
) {
  ContainerOptions options = input;
  UIState &ui = state();
  if (options.padding < 0.0f) {
    options.padding = column ? ui.theme.theme.defaultPadding : 0.0f;
  }
  validateOptions(options);
  return options;
}

} // namespace

namespace detail {

void BeginUIFrame() {
  UIState &ui = state();
  ui.active = true;
  ui.reset();
}

void EndUIFrame() {
  UIState &ui = state();
  if (!ui.active) {
    throw std::logic_error("UI frame is not active.");
  }
  if (ui.stack.size() != 1) {
    ui.active = false;
    throw std::logic_error("UI containers must be balanced within the frame.");
  }
  ui.active = false;
  if (ui.nodes.size() == 1) {
    ui.nodes.clear();
    ui.stack.clear();
    ui.textArena.clear();
    return;
  }
  ensureFont(ui);
  auto &renderer = detail::activeRenderer();
  ui.viewport = renderer.getViewportSize();
  measure(ui, 0, ui.viewport.x, ui.viewport.y);
  arrange(ui, 0, 0.0f, 0.0f);
  renderer.beginOverlayPass();
  renderer.pushClipRect(RectF{0.0f, 0.0f, ui.viewport.x, ui.viewport.y});
  try {
    draw(ui, 0);
  } catch (...) {
    renderer.popClipRect();
    ui.nodes.clear();
    ui.stack.clear();
    ui.textArena.clear();
    throw;
  }
  renderer.popClipRect();
  ui.nodes.clear();
  ui.stack.clear();
  ui.textArena.clear();
}

void ResetUI() noexcept {
  try {
    UIState &ui = state();
    ui.active = false;
    ui.nodes.clear();
    ui.stack.clear();
    ui.textArena.clear();
    ui.theme.theme = UITheme{};
    ui.theme.hasTheme = false;
  } catch (...) {
  }
}

void PushColumn(const ContainerOptions &options) {
  UIState &ui = state();
  if (!ui.active) {
    throw std::logic_error("UI calls are only valid during a frame.");
  }
  addNode(ui, Node::Kind::Column, normalize(options, true));
}

void PushRow(const ContainerOptions &options) {
  UIState &ui = state();
  if (!ui.active) {
    throw std::logic_error("UI calls are only valid during a frame.");
  }
  addNode(ui, Node::Kind::Row, normalize(options, false));
}

void PopContainer() {
  UIState &ui = state();
  if (ui.stack.size() > 1) {
    ui.stack.pop_back();
  }
}

} // namespace detail

void UI::SetTheme(const UITheme &theme) {
  if (!std::isfinite(theme.fontSize) || theme.fontSize <= 0.0f ||
      !std::isfinite(theme.defaultPadding) || theme.defaultPadding < 0.0f ||
      !std::isfinite(theme.defaultGap) || theme.defaultGap < 0.0f ||
      !std::isfinite(theme.defaultCornerRadius) ||
      theme.defaultCornerRadius < 0.0f) {
    throw std::invalid_argument(
      "UI theme sizes must be finite, with a positive font size."
    );
  }
  UIState &ui = state();
  ui.theme.theme = theme;
  ui.theme.hasTheme = true;
}

void UI::Text(std::string_view text, const TextOptions &options) {
  UIState &ui = state();
  if (!ui.active) {
    throw std::logic_error("UI calls are only valid during a frame.");
  }
  ensureFont(ui);
  const float fontSize =
    options.fontSize > 0.0f ? options.fontSize : ui.theme.theme.fontSize;
  if (!std::isfinite(fontSize) || fontSize <= 0.0f) {
    throw std::invalid_argument(
      "UI::Text font size must be positive and finite."
    );
  }
  const std::size_t offset = ui.textArena.size();
  ui.textArena.append(text);
  const std::size_t id = ui.nodes.size();
  ui.nodes.push_back(
    Node{
      .kind = Node::Kind::Text,
      .textOffset = offset,
      .textLength = text.size(),
      .font = ui.theme.theme.font,
      .fontSize = fontSize,
      .textColor =
        options.color == 0 ? ui.theme.theme.textColor : options.color,
    }
  );
  Node &parent = ui.nodes[ui.stack.back()];
  if (parent.lastChild == 0) {
    parent.firstChild = id;
  } else {
    ui.nodes[parent.lastChild].nextSibling = id;
  }
  parent.lastChild = id;
}

void UI::Spacer(const SizeRule &width, const SizeRule &height) {
  UIState &ui = state();
  if (!ui.active) {
    throw std::logic_error("UI calls are only valid during a frame.");
  }
  validateRule(width, "spacer width");
  validateRule(height, "spacer height");
  const std::size_t id = ui.nodes.size();
  ui.nodes.push_back(
    Node{
      .kind = Node::Kind::Spacer,
      .spacerWidth = width,
      .spacerHeight = height,
    }
  );
  Node &parent = ui.nodes[ui.stack.back()];
  if (parent.lastChild == 0) {
    parent.firstChild = id;
  } else {
    ui.nodes[parent.lastChild].nextSibling = id;
  }
  parent.lastChild = id;
}

} // namespace cass::engine
