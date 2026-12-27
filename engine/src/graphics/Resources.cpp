module;
#include <filesystem>

module cass.engine.graphics.resources;

import cass.engine.graphics.detail.active_renderer;
import cass.engine.graphics.renderer2d;

namespace cass::engine {

Texture2D::Texture2D(
  const std::filesystem::path &path, TextureOptions options
) {
  m_handle = detail::activeRenderer().loadTexture(
    path, options.filter, options.wrap
  );
}

Vector2<float> Texture2D::size() const noexcept {
  return m_handle ? m_handle->size() : Vector2<float>{};
}

} // namespace cass::engine
