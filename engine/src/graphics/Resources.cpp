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

Vec2 Texture2D::size() const noexcept {
  return m_handle ? m_handle->getSize() : Vec2{};
}

} // namespace cass::engine
