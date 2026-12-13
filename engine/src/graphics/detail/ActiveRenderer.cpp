module;
#include <stdexcept>

module cass.engine.graphics.detail.active_renderer;

import cass.engine.graphics.renderer2d;

namespace cass::engine::detail {
namespace {

Renderer2D *s_activeRenderer = nullptr;

} // namespace

void bindRenderer(Renderer2D *renderer) noexcept {
  s_activeRenderer = renderer;
}

Renderer2D &activeRenderer() {
  if (s_activeRenderer == nullptr) {
    throw std::logic_error("No active Renderer2D: is an Application running?");
  }
  return *s_activeRenderer;
}

} // namespace cass::engine::detail
