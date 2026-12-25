module;
#include <filesystem>
#include <stdexcept>
#include <utility>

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

Font2D::Font2D(const std::filesystem::path &path, FontOptions options)
    : m_handle(
        Font::LoadFromFile(path, options.atlasGlyphSize, options.pixelRange)
      ) {}

Font2D Font2D::systemDefault() {
  const std::filesystem::path candidates[] = {
    "C:/Windows/Fonts/segoeui.ttf",
    "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
    "/usr/share/fonts/truetype/liberation2/LiberationSans-Regular.ttf",
    "/System/Library/Fonts/Helvetica.ttc",
  };
  for (const auto &candidate : candidates) {
    std::error_code error;
    if (std::filesystem::is_regular_file(candidate, error)) {
      Font2D font(candidate);
      const std::filesystem::path emojiCandidates[] = {
        "C:/Windows/Fonts/seguiemj.ttf",
        "/usr/share/fonts/truetype/noto/NotoColorEmoji.ttf",
        "/usr/share/fonts/noto/NotoColorEmoji.ttf",
        "/System/Library/Fonts/Apple Color Emoji.ttc",
      };
      for (const auto &emojiCandidate : emojiCandidates) {
        std::error_code emojiError;
        if (std::filesystem::is_regular_file(emojiCandidate, emojiError)) {
          try {
            font.addFallback(Font2D(emojiCandidate));
          } catch (const std::exception &) {
            // Emoji support is optional; the main UI font is still usable.
          }
          break;
        }
      }
      return font;
    }
  }
  throw std::runtime_error(
    "Font2D::systemDefault could not find a supported host UI font."
  );
}

void Font2D::addFallback(const Font2D &fallback) {
  if (m_handle && fallback.m_handle) {
    m_handle->addFallback(fallback.m_handle);
  }
}

Font2D Font2D::fromAtlas(
  const std::filesystem::path &jsonPath,
  const std::filesystem::path &pngPath
) {
  return Font2D(Font::LoadFromAtlas(jsonPath, pngPath));
}

} // namespace cass::engine
