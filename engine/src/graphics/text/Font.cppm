module;
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_OUTLINE_H
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string_view>
#include <unordered_map>
#include <vector>

export module cass.engine.graphics.text.font;

export import cass.engine.graphics.types;
export import cass.engine.graphics.vulkan.texture;

export namespace cass::engine {

enum class TextAlign { Left, Center, Right };

struct GlyphInfo {
  bool valid = false;
  bool hasVisual = false;
  bool isColorBitmap = false;
  bool isCoverageBitmap = false;
  bool hasTrueDistance = false;
  uint32_t ftGlyphIndex = 0;

  // Normalized to 1.0 em (Y up in font space, converted on draw)
  float advance = 0.0f;
  float planeLeft = 0.0f;
  float planeBottom = 0.0f;
  float planeRight = 0.0f;
  float planeTop = 0.0f;

  UVRect uv{};
  TextureHandle atlasTexture;
  float pxRange = 6.0f;
};

/// A loaded font and its glyph atlases.
///
/// Drawing always targets the renderer of the running `Application`, so a font
/// is not bound to one renderer and cannot outlive it: its atlas textures are
/// GPU resources owned by that application.
class Font : public std::enable_shared_from_this<Font> {
public:
  ~Font();

  Font(const Font &) = delete;
  Font &operator=(const Font &) = delete;

  /// Loads a TTF/OTF/TTC font and caches rasterized glyphs per requested size.
  /// Drawing uses the renderer of the running `Application`; a font cannot be
  /// bound to a specific one.
  static std::shared_ptr<Font> LoadFromFile(
    const std::filesystem::path &ttfPath, float atlasGlyphSize = 48.0f,
    float pxRange = 6.0f
  );

  /// Loads a pre-generated msdf-atlas-gen JSON + PNG atlas using cass::Json and
  /// stb_image.
  static std::shared_ptr<Font> LoadFromAtlas(
    const std::filesystem::path &jsonPath, const std::filesystem::path &pngPath
  );

  void addFallback(const std::shared_ptr<Font> &fallbackFont);

  void drawText(
    std::string_view text, Vec2 position, float fontSize, const Color &color,
    const Color &outlineColor = Color::Transparent(), float outlineWidth = 0.0f,
    float maxWidth = 0.0f, float lineSpacing = 1.0f,
    TextAlign align = TextAlign::Left, float layer = 0.0f
  );

  Vec2 measureText(
    std::string_view text, float fontSize, float maxWidth = 0.0f,
    float lineSpacing = 1.0f
  );

  float getLineHeight() const { return m_lineHeight; }
  float getAscender() const { return m_ascender; }
  float getDescender() const { return m_descender; }

private:
  struct AtlasPage {
    TextureHandle texture;
    uint32_t width = 1024;
    uint32_t height = 1024;
    uint32_t cursorX = 1;
    uint32_t cursorY = 1;
    uint32_t rowHeight = 0;
  };

  struct ResolvedGlyph {
    const GlyphInfo *glyph = nullptr;
    Font *ownerFont = nullptr;
  };

  FT_Face m_face = nullptr;
  bool m_isScalable = true;
  float m_atlasGlyphSize = 48.0f;
  float m_pxRange = 6.0f;
  float m_bitmapReferencePx = 48.0f;

  // Metrics normalized to 1.0 em
  float m_lineHeight = 1.2f;
  float m_ascender = 0.9f;
  float m_descender = -0.25f;

  std::vector<AtlasPage> m_msdfPages;
  std::vector<AtlasPage> m_colorPages;
  std::unordered_map<uint32_t, GlyphInfo> m_glyphs;
  std::unordered_map<uint64_t, GlyphInfo> m_sizeGlyphs;
  std::unordered_map<uint64_t, float> m_kerningCache;
  std::vector<std::shared_ptr<Font>> m_fallbacks;

  Font();

  ResolvedGlyph resolveCodepoint(uint32_t codepoint);
  ResolvedGlyph resolveCodepointAtSize(uint32_t codepoint, uint32_t pixelSize);
  const GlyphInfo *getOrCreateGlyph(uint32_t codepoint);
  const GlyphInfo *
  getOrCreateGlyphAtSize(uint32_t codepoint, uint32_t pixelSize);
  float getKerning(
    uint32_t leftCp, uint32_t rightCp, const ResolvedGlyph &left,
    const ResolvedGlyph &right
  );

  bool packIntoPages(
    std::vector<AtlasPage> &pages, TextureFilter filter, uint32_t w, uint32_t h,
    const std::vector<uint8_t> &rgba, TextureHandle &outTex, UVRect &outUv
  );
};

using FontHandle = std::shared_ptr<Font>;

} // namespace cass::engine
