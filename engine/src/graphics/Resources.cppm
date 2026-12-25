module;
#include <cstdint>
#include <filesystem>
#include <utility>

export module cass.engine.graphics.resources;

export import cass.engine.graphics.text.font;
export import cass.engine.graphics.types;
export import cass.engine.graphics.vulkan.texture;

export namespace cass::engine {

struct TextureOptions {
  TextureFilter filter = TextureFilter::Linear;
  TextureWrap wrap = TextureWrap::ClampToEdge;
};

/// Declarative owner of a loaded GPU texture. Copies share the same immutable
/// image. The value must not outlive the Application that loaded it.
class Texture2D {
public:
  explicit Texture2D(
    const std::filesystem::path &path, TextureOptions options = {}
  );

  [[nodiscard]] bool valid() const noexcept { return static_cast<bool>(m_handle); }
  [[nodiscard]] Vec2 size() const noexcept;

  /// Low-level texture used by engine facades.
  [[nodiscard]] const TextureHandle &handle() const noexcept { return m_handle; }

private:
  TextureHandle m_handle;
};

struct FontOptions {
  float atlasGlyphSize = 48.0f;
  float pixelRange = 6.0f;
};

/// A loaded font value. Copies share glyph atlases.
class Font2D {
public:
  explicit Font2D(
    const std::filesystem::path &path, FontOptions options = {}
  );

  /// Loads a conventional UI font from the host OS. This is a convenience for
  /// demos and tooling; shipping applications should name their own font.
  [[nodiscard]] static Font2D systemDefault();
  [[nodiscard]] static Font2D fromAtlas(
    const std::filesystem::path &jsonPath,
    const std::filesystem::path &pngPath
  );

  /// Adds a fallback for codepoints missing from this font, such as color
  /// emojis. Fallbacks are shared with copies of this font.
  void addFallback(const Font2D &fallback);

  [[nodiscard]] bool valid() const noexcept { return static_cast<bool>(m_handle); }
  [[nodiscard]] const FontHandle &handle() const noexcept { return m_handle; }

private:
  explicit Font2D(FontHandle handle) : m_handle(std::move(handle)) {}
  FontHandle m_handle;
};

} // namespace cass::engine
