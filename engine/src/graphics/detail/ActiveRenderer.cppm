module;
#include <stdexcept>

export module cass.engine.graphics.detail.active_renderer;

import cass.engine.graphics.renderer2d;

export namespace cass::engine::detail {

/// Binds the renderer owned by the running `Application`. Passing `nullptr`
/// unbinds it. Internal wiring: not part of the game-facing API.
void bindRenderer(Renderer2D *renderer) noexcept;

/// The currently bound renderer.
/// @throws std::logic_error when no `Application` is running.
Renderer2D &activeRenderer();

} // namespace cass::engine::detail
