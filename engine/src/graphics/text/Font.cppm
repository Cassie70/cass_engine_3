module;
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string_view>

export module cass.engine.graphics.text.font;

export import cass.engine.graphics.types;
export import cass.engine.graphics.vulkan.texture;

export namespace cass::engine {

enum class TextAlign { Left, Center, Right };
enum class TextRenderMode { MSDF, Bitmap };

struct FontOptions {
  float atlasGlyphSize = 48.0f;
  float pixelRange = 6.0f;
};

/// A loaded font value. Copies share glyph atlases.
///
/// Drawing always targets the renderer of the running `Application`, so a font
/// is not bound to one renderer and cannot outlive it: its atlas textures are
/// GPU resources owned by that application.
class Font {
public:
  Font() = default;

  /// Loads a TTF/OTF/TTC font and lazily generates MSDF glyphs on demand.
  explicit Font(const std::filesystem::path &ttfPath, FontOptions options = {});

  /// Loads a conventional UI font from the host OS. This is a convenience for
  /// demos and tooling; shipping applications should name their own font.
  [[nodiscard]] static Font systemDefault();

  /// Loads a pre-generated msdf-atlas-gen JSON + PNG atlas using cass::Json and
  /// stb_image.
  [[nodiscard]] static Font fromAtlas(
    const std::filesystem::path &jsonPath, const std::filesystem::path &pngPath
  );

  /// Adds a fallback for codepoints missing from this font, such as color
  /// emojis. Fallbacks are shared with copies of this font.
  void addFallback(const Font &fallback);

  void drawText(
    std::string_view text, Vec2 position, float fontSize, const Color &color,
    const Color &outlineColor = Color::Transparent(), float outlineWidth = 0.0f,
    float maxWidth = 0.0f, float lineSpacing = 1.0f,
    TextAlign align = TextAlign::Left, float layer = 0.0f,
    TextRenderMode mode = TextRenderMode::MSDF
  ) const;

  [[nodiscard]] Vec2 measureText(
    std::string_view text, float fontSize, float maxWidth = 0.0f,
    float lineSpacing = 1.0f, TextRenderMode mode = TextRenderMode::MSDF
  ) const;

  [[nodiscard]] float getLineHeight() const;
  [[nodiscard]] float getAscender() const;
  [[nodiscard]] float getDescender() const;

  [[nodiscard]] bool valid() const noexcept { return static_cast<bool>(m_state); }
  [[nodiscard]] explicit operator bool() const noexcept { return valid(); }

private:
  struct State;
  explicit Font(std::shared_ptr<State> state) noexcept
      : m_state(std::move(state)) {}

  std::shared_ptr<State> m_state;
};

} // namespace cass::engine
