module;
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_OUTLINE_H
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

module cass.engine.graphics.text.font;

import cass.json;
import cass.engine.graphics.detail.active_renderer;
import cass.engine.graphics.renderer2d;
import cass.engine.graphics.text.detail.msdf_generator;

namespace cass::engine {

namespace {

class FreeTypeLibrary {
public:
  static FT_Library instance() {
    static FreeTypeLibrary lib;
    return lib.m_library;
  }

private:
  FT_Library m_library = nullptr;

  FreeTypeLibrary() {
    if (FT_Init_FreeType(&m_library) != 0) {
      throw std::runtime_error("Failed to initialize FreeType library.");
    }
  }

  ~FreeTypeLibrary() {
    if (m_library != nullptr) {
      FT_Done_FreeType(m_library);
    }
  }
};

uint32_t decodeUtf8Next(std::string_view text, size_t &i) {
  const auto byte0 = static_cast<uint8_t>(text[i]);
  if ((byte0 & 0x80) == 0) {
    ++i;
    return byte0;
  }

  auto readCont = [&](size_t offset) -> uint8_t {
    if (i + offset >= text.size()) {
      return 0;
    }
    return static_cast<uint8_t>(text[i + offset]);
  };

  if ((byte0 & 0xE0) == 0xC0 && i + 1 < text.size()) {
    uint8_t b1 = readCont(1);
    if ((b1 & 0xC0) == 0x80) {
      i += 2;
      return ((byte0 & 0x1Fu) << 6) | (b1 & 0x3Fu);
    }
  } else if ((byte0 & 0xF0) == 0xE0 && i + 2 < text.size()) {
    uint8_t b1 = readCont(1);
    uint8_t b2 = readCont(2);
    if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80) {
      i += 3;
      return ((byte0 & 0x0Fu) << 12) | ((b1 & 0x3Fu) << 6) | (b2 & 0x3Fu);
    }
  } else if ((byte0 & 0xF8) == 0xF0 && i + 3 < text.size()) {
    uint8_t b1 = readCont(1);
    uint8_t b2 = readCont(2);
    uint8_t b3 = readCont(3);
    if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80 && (b3 & 0xC0) == 0x80) {
      i += 4;
      return ((byte0 & 0x07u) << 18) | ((b1 & 0x3Fu) << 12) |
             ((b2 & 0x3Fu) << 6) | (b3 & 0x3Fu);
    }
  }

  ++i;
  return 0xFFFDu;
}

double jsonNumber(const cass::Json &j) {
  if (j.isDouble()) {
    return j.get<double>();
  }
  if (j.isInt()) {
    return static_cast<double>(j.get<std::int64_t>());
  }
  throw std::runtime_error("Expected JSON number.");
}

uint32_t jsonUInt(const cass::Json &j) {
  if (j.isInt()) {
    return static_cast<uint32_t>(j.get<std::int64_t>());
  }
  if (j.isDouble()) {
    return static_cast<uint32_t>(j.get<double>());
  }
  throw std::runtime_error("Expected JSON integer.");
}

uint64_t kerningKey(uint32_t a, uint32_t b) {
  return (static_cast<uint64_t>(a) << 32) | static_cast<uint64_t>(b);
}

bool isIgnoredControlOrSelector(uint32_t cp) {
  return cp == 0xFE0Eu || cp == 0xFE0Fu || cp == 0x200Du || cp == '\r';
}

} // namespace

Font::Font() = default;

Font::~Font() {
  if (m_face != nullptr) {
    FT_Done_Face(m_face);
    m_face = nullptr;
  }
}

std::shared_ptr<Font> Font::LoadFromFile(
  const std::filesystem::path &ttfPath, float atlasGlyphSize, float pxRange
) {
  auto font = std::shared_ptr<Font>(new Font());
  font->m_atlasGlyphSize = std::max(16.0f, atlasGlyphSize);
  font->m_pxRange = std::max(2.0f, pxRange);

  FT_Library lib = FreeTypeLibrary::instance();
  std::string pathStr = ttfPath.string();
  if (FT_New_Face(lib, pathStr.c_str(), 0, &font->m_face) != 0) {
    throw std::runtime_error("Failed to load font file: " + pathStr);
  }

  FT_Select_Charmap(font->m_face, FT_ENCODING_UNICODE);
  font->m_isScalable = FT_IS_SCALABLE(font->m_face) != 0;

  if (font->m_isScalable && font->m_face->units_per_EM > 0) {
    FT_Set_Pixel_Sizes(
      font->m_face, 0, static_cast<FT_UInt>(font->m_atlasGlyphSize)
    );
    double upem = static_cast<double>(font->m_face->units_per_EM);
    font->m_ascender = static_cast<float>(font->m_face->ascender / upem);
    font->m_descender = static_cast<float>(font->m_face->descender / upem);
    font->m_lineHeight = static_cast<float>(font->m_face->height / upem);
    font->m_bitmapReferencePx = font->m_atlasGlyphSize;
  } else if (font->m_face->num_fixed_sizes > 0) {
    int bestIdx = 0;
    int bestDiff = std::numeric_limits<int>::max();
    for (int i = 0; i < font->m_face->num_fixed_sizes; ++i) {
      int diff = std::abs(
        static_cast<int>(font->m_face->available_sizes[i].height) -
        static_cast<int>(font->m_atlasGlyphSize)
      );
      if (diff < bestDiff) {
        bestDiff = diff;
        bestIdx = i;
      }
    }
    FT_Select_Size(font->m_face, bestIdx);
    float px =
      static_cast<float>(font->m_face->available_sizes[bestIdx].height);
    px = std::max(px, 1.0f);
    font->m_bitmapReferencePx = px;
    font->m_ascender =
      static_cast<float>(font->m_face->size->metrics.ascender) / (64.0f * px);
    font->m_descender =
      static_cast<float>(font->m_face->size->metrics.descender) / (64.0f * px);
    font->m_lineHeight =
      static_cast<float>(font->m_face->size->metrics.height) / (64.0f * px);
  }

  return font;
}

std::shared_ptr<Font> Font::LoadFromAtlas(
  const std::filesystem::path &jsonPath, const std::filesystem::path &pngPath
) {
  auto parsed = cass::Json::file(jsonPath);
  if (!parsed) {
    throw std::runtime_error(
      "Failed to parse font atlas JSON: " + parsed.error()
    );
  }

  const cass::Json &root = *parsed;
  auto font = std::shared_ptr<Font>(new Font());
  TextureHandle atlasTex =
    detail::activeRenderer().loadTexture(pngPath, TextureFilter::Linear);

  const auto &atlas = root["atlas"];
  double atlasW = jsonNumber(atlas["width"]);
  double atlasH = jsonNumber(atlas["height"]);
  double emSize = jsonNumber(atlas["size"]);
  font->m_atlasGlyphSize = static_cast<float>(emSize);
  font->m_pxRange = static_cast<float>(jsonNumber(atlas["distanceRange"]));

  bool yOriginBottom = true;
  if (atlas.get<cass::JsonObject>().contains("yOrigin")) {
    yOriginBottom = (atlas["yOrigin"].get<std::string>() != "top");
  }

  const auto &metrics = root["metrics"];
  font->m_lineHeight = static_cast<float>(jsonNumber(metrics["lineHeight"]));
  font->m_ascender = static_cast<float>(jsonNumber(metrics["ascender"]));
  font->m_descender = static_cast<float>(jsonNumber(metrics["descender"]));

  const auto &glyphsArr = root["glyphs"];
  for (size_t i = 0; i < glyphsArr.size(); ++i) {
    const auto &g = glyphsArr[i];
    const auto &gObj = g.get<cass::JsonObject>();
    uint32_t cp = jsonUInt(g["unicode"]);

    GlyphInfo info;
    info.valid = true;
    info.advance = static_cast<float>(jsonNumber(g["advance"]));
    info.atlasTexture = atlasTex;
    info.pxRange = font->m_pxRange;

    if (gObj.contains("planeBounds") && gObj.contains("atlasBounds")) {
      const auto &pb = g["planeBounds"];
      const auto &ab = g["atlasBounds"];
      info.hasVisual = true;
      info.planeLeft = static_cast<float>(jsonNumber(pb["left"]));
      info.planeBottom = static_cast<float>(jsonNumber(pb["bottom"]));
      info.planeRight = static_cast<float>(jsonNumber(pb["right"]));
      info.planeTop = static_cast<float>(jsonNumber(pb["top"]));

      double l = jsonNumber(ab["left"]) / atlasW;
      double r = jsonNumber(ab["right"]) / atlasW;
      double b = jsonNumber(ab["bottom"]) / atlasH;
      double t = jsonNumber(ab["top"]) / atlasH;

      if (yOriginBottom) {
        info.uv = {
          static_cast<float>(l),
          static_cast<float>(1.0 - t),
          static_cast<float>(r),
          static_cast<float>(1.0 - b),
        };
      } else {
        info.uv = {
          static_cast<float>(l),
          static_cast<float>(t),
          static_cast<float>(r),
          static_cast<float>(b),
        };
      }
    }

    font->m_glyphs.emplace(cp, std::move(info));
  }

  const auto &rootObj = root.get<cass::JsonObject>();
  if (rootObj.contains("kerning")) {
    const auto &kernArr = root["kerning"];
    for (size_t i = 0; i < kernArr.size(); ++i) {
      const auto &k = kernArr[i];
      uint32_t u1 = jsonUInt(k["unicode1"]);
      uint32_t u2 = jsonUInt(k["unicode2"]);
      float adv = static_cast<float>(jsonNumber(k["advance"]));
      font->m_kerningCache[kerningKey(u1, u2)] = adv;
    }
  }

  return font;
}

void Font::addFallback(const std::shared_ptr<Font> &fallbackFont) {
  if (fallbackFont && fallbackFont.get() != this) {
    m_fallbacks.push_back(fallbackFont);
  }
}

bool Font::packIntoPages(
  std::vector<AtlasPage> &pages, TextureFilter filter, uint32_t w, uint32_t h,
  const std::vector<uint8_t> &rgba, TextureHandle &outTex, UVRect &outUv
) {
  constexpr uint32_t kPageSize = 1024;
  constexpr uint32_t kPad = 1;

  if (w + kPad * 2 > kPageSize || h + kPad * 2 > kPageSize) {
    return false;
  }

  for (auto &page : pages) {
    if (page.cursorX + w + kPad > page.width) {
      page.cursorX = kPad;
      page.cursorY += page.rowHeight + kPad;
      page.rowHeight = 0;
    }
    if (page.cursorY + h + kPad <= page.height) {
      page.texture->updateRegion(page.cursorX, page.cursorY, w, h, rgba.data());
      outTex = page.texture;
      outUv = UVRect::FromPixels(
        static_cast<float>(page.cursorX), static_cast<float>(page.cursorY),
        static_cast<float>(w), static_cast<float>(h),
        static_cast<float>(page.width), static_cast<float>(page.height)
      );
      page.cursorX += w + kPad;
      page.rowHeight = std::max(page.rowHeight, h);
      return true;
    }
  }

  AtlasPage newPage;
  newPage.width = kPageSize;
  newPage.height = kPageSize;
  newPage.texture = detail::activeRenderer().createEmptyTexture(
    kPageSize, kPageSize, filter, TextureWrap::ClampToEdge
  );
  newPage.cursorX = kPad;
  newPage.cursorY = kPad;
  newPage.rowHeight = h;

  newPage.texture->updateRegion(kPad, kPad, w, h, rgba.data());
  outTex = newPage.texture;
  outUv = UVRect::FromPixels(
    static_cast<float>(kPad), static_cast<float>(kPad), static_cast<float>(w),
    static_cast<float>(h), static_cast<float>(kPageSize),
    static_cast<float>(kPageSize)
  );
  newPage.cursorX += w + kPad;
  pages.push_back(std::move(newPage));
  return true;
}

const GlyphInfo *Font::getOrCreateGlyph(uint32_t codepoint) {
  if (auto it = m_glyphs.find(codepoint); it != m_glyphs.end()) {
    return &it->second;
  }

  if (m_face == nullptr) {
    return nullptr;
  }

  FT_UInt glyphIdx = FT_Get_Char_Index(m_face, codepoint);
  if (glyphIdx == 0) {
    return nullptr;
  }

  GlyphInfo info;
  info.valid = true;
  info.ftGlyphIndex = glyphIdx;
  info.pxRange = m_pxRange;

  // Attempt color glyph loading first if the font has color tables (Emojis)
  if (FT_HAS_COLOR(m_face)) {
    if (
      FT_Load_Glyph(m_face, glyphIdx, FT_LOAD_COLOR | FT_LOAD_RENDER) == 0 &&
      m_face->glyph->format == FT_GLYPH_FORMAT_BITMAP &&
      m_face->glyph->bitmap.pixel_mode == FT_PIXEL_MODE_BGRA
    ) {
      const FT_Bitmap &bmp = m_face->glyph->bitmap;
      float refPx = std::max(m_bitmapReferencePx, 1.0f);
      info.isColorBitmap = true;
      info.advance =
        static_cast<float>(m_face->glyph->advance.x) / (64.0f * refPx);

      if (bmp.width > 0 && bmp.rows > 0 && bmp.buffer != nullptr) {
        std::vector<uint8_t> rgba(
          static_cast<size_t>(bmp.width) * bmp.rows * 4
        );
        for (uint32_t y = 0; y < bmp.rows; ++y) {
          const uint8_t *row =
            bmp.buffer + static_cast<size_t>(y) * std::abs(bmp.pitch);
          for (uint32_t x = 0; x < bmp.width; ++x) {
            uint8_t b = row[x * 4 + 0];
            uint8_t g = row[x * 4 + 1];
            uint8_t r = row[x * 4 + 2];
            uint8_t a = row[x * 4 + 3];
            // Un-premultiply FreeType BGRA so SrcAlpha blending has no dark
            // halos
            if (a > 0 && a < 255) {
              r = static_cast<uint8_t>(
                std::min(255, (static_cast<int>(r) * 255) / a)
              );
              g = static_cast<uint8_t>(
                std::min(255, (static_cast<int>(g) * 255) / a)
              );
              b = static_cast<uint8_t>(
                std::min(255, (static_cast<int>(b) * 255) / a)
              );
            }
            size_t dst = (static_cast<size_t>(y) * bmp.width + x) * 4;
            rgba[dst + 0] = r;
            rgba[dst + 1] = g;
            rgba[dst + 2] = b;
            rgba[dst + 3] = a;
          }
        }

        if (
          packIntoPages(
            m_colorPages, TextureFilter::Linear, bmp.width, bmp.rows, rgba,
            info.atlasTexture, info.uv
          )
        ) {
          info.hasVisual = true;
          float left = static_cast<float>(m_face->glyph->bitmap_left) / refPx;
          float top = static_cast<float>(m_face->glyph->bitmap_top) / refPx;
          float wEm = static_cast<float>(bmp.width) / refPx;
          float hEm = static_cast<float>(bmp.rows) / refPx;
          info.planeLeft = left;
          info.planeTop = top;
          info.planeRight = left + wEm;
          info.planeBottom = top - hEm;
        }
      }

      auto [inserted, _] = m_glyphs.emplace(codepoint, std::move(info));
      return &inserted->second;
    }
  }

  // Standard scalable vector glyph -> Runtime MTSDF generation
  if (!m_isScalable || m_face->units_per_EM == 0) {
    return nullptr;
  }

  if (
    FT_Load_Glyph(m_face, glyphIdx, FT_LOAD_NO_SCALE | FT_LOAD_NO_BITMAP) != 0
  ) {
    return nullptr;
  }

  double upem = static_cast<double>(m_face->units_per_EM);
  info.advance = static_cast<float>(m_face->glyph->metrics.horiAdvance / upem);

  FT_BBox cbox{};
  FT_Outline_Get_CBox(&m_face->glyph->outline, &cbox);
  if (
    cbox.xMax > cbox.xMin && cbox.yMax > cbox.yMin &&
    m_face->glyph->outline.n_contours > 0
  ) {
    double scale = static_cast<double>(m_atlasGlyphSize) / upem;
    double pad = std::ceil(m_pxRange * 0.5) + 2.0;

    double scaledMinX = static_cast<double>(cbox.xMin) * scale;
    double scaledMinY = static_cast<double>(cbox.yMin) * scale;
    double scaledMaxX = static_cast<double>(cbox.xMax) * scale;
    double scaledMaxY = static_cast<double>(cbox.yMax) * scale;

    uint32_t bmpW =
      static_cast<uint32_t>(std::ceil(scaledMaxX - scaledMinX) + 2.0 * pad);
    uint32_t bmpH =
      static_cast<uint32_t>(std::ceil(scaledMaxY - scaledMinY) + 2.0 * pad);

    double translateX = pad - scaledMinX;
    double translateY = pad - scaledMinY;

    auto msdfPixels = MsdfGenerator::generateFromFace(
      m_face, bmpW, bmpH, scale, translateX, translateY, m_pxRange
    );

    if (
      packIntoPages(
        m_msdfPages, TextureFilter::Linear, bmpW, bmpH, msdfPixels,
        info.atlasTexture, info.uv
      )
    ) {
      info.hasVisual = true;
      info.hasTrueDistance = true;
      double invAtlasPx = 1.0 / static_cast<double>(m_atlasGlyphSize);
      info.planeLeft = static_cast<float>(-translateX * invAtlasPx);
      info.planeBottom = static_cast<float>(-translateY * invAtlasPx);
      info.planeRight = static_cast<float>((bmpW - translateX) * invAtlasPx);
      info.planeTop = static_cast<float>((bmpH - translateY) * invAtlasPx);
    }
  }

  auto [inserted, _] = m_glyphs.emplace(codepoint, std::move(info));
  return &inserted->second;
}

const GlyphInfo *
Font::getOrCreateGlyphAtSize(uint32_t codepoint, uint32_t pixelSize) {
  uint64_t key = (static_cast<uint64_t>(pixelSize) << 32) | codepoint;
  if (auto it = m_sizeGlyphs.find(key); it != m_sizeGlyphs.end()) {
    return &it->second;
  }
  if (m_face == nullptr) {
    return nullptr;
  }

  FT_UInt glyphIdx = FT_Get_Char_Index(m_face, codepoint);
  if (glyphIdx == 0) {
    return nullptr;
  }

  GlyphInfo info;
  info.valid = true;
  info.ftGlyphIndex = glyphIdx;
  info.pxRange = m_pxRange;

  float referencePx = static_cast<float>(std::max(pixelSize, 1u));
  if (m_isScalable) {
    if (FT_Set_Pixel_Sizes(m_face, 0, pixelSize) != 0) {
      return nullptr;
    }
    if (
      FT_Load_Glyph(m_face, glyphIdx, FT_LOAD_NO_SCALE | FT_LOAD_NO_BITMAP) != 0
    ) {
      return nullptr;
    }
    info.advance = static_cast<float>(m_face->glyph->metrics.horiAdvance) /
                   static_cast<float>(m_face->units_per_EM);
    FT_Set_Pixel_Sizes(m_face, 0, pixelSize);
  } else {
    int bestIdx = 0;
    int bestDiff = std::numeric_limits<int>::max();
    for (int i = 0; i < m_face->num_fixed_sizes; ++i) {
      int diff = std::abs(
        static_cast<int>(m_face->available_sizes[i].height) -
        static_cast<int>(pixelSize)
      );
      if (diff < bestDiff) {
        bestDiff = diff;
        bestIdx = i;
      }
    }
    if (m_face->num_fixed_sizes > 0) {
      FT_Select_Size(m_face, bestIdx);
      referencePx = std::max(
        static_cast<float>(m_face->available_sizes[bestIdx].height), 1.0f
      );
    }
  }

  bool colorBitmap =
    FT_HAS_COLOR(m_face) &&
    FT_Load_Glyph(m_face, glyphIdx, FT_LOAD_COLOR | FT_LOAD_RENDER) == 0 &&
    m_face->glyph->format == FT_GLYPH_FORMAT_BITMAP &&
    m_face->glyph->bitmap.pixel_mode == FT_PIXEL_MODE_BGRA;
  if (!colorBitmap) {
    if (
      FT_Load_Glyph(
        m_face, glyphIdx, FT_LOAD_DEFAULT | FT_LOAD_TARGET_NORMAL
      ) != 0
    ) {
      return nullptr;
    }
    if (
      m_face->glyph->format != FT_GLYPH_FORMAT_BITMAP &&
      FT_Render_Glyph(m_face->glyph, FT_RENDER_MODE_NORMAL) != 0
    ) {
      return nullptr;
    }
  }

  FT_GlyphSlot slot = m_face->glyph;
  if (!m_isScalable) {
    info.advance = static_cast<float>(slot->advance.x) / (64.0f * referencePx);
  }

  const FT_Bitmap &bitmap = slot->bitmap;
  if (bitmap.width > 0 && bitmap.rows > 0 && bitmap.buffer != nullptr) {
    std::vector<uint8_t> rgba(
      static_cast<size_t>(bitmap.width) * bitmap.rows * 4, 255
    );
    const int pitch = std::abs(bitmap.pitch);
    for (uint32_t y = 0; y < bitmap.rows; ++y) {
      uint32_t sourceY = bitmap.pitch >= 0 ? y : bitmap.rows - 1 - y;
      const uint8_t *row = bitmap.buffer + static_cast<size_t>(sourceY) * pitch;
      for (uint32_t x = 0; x < bitmap.width; ++x) {
        size_t dst = (static_cast<size_t>(y) * bitmap.width + x) * 4;
        if (colorBitmap) {
          uint8_t b = row[x * 4 + 0];
          uint8_t g = row[x * 4 + 1];
          uint8_t r = row[x * 4 + 2];
          uint8_t a = row[x * 4 + 3];
          if (a > 0 && a < 255) {
            r = static_cast<uint8_t>(
              std::min(255, (static_cast<int>(r) * 255) / a)
            );
            g = static_cast<uint8_t>(
              std::min(255, (static_cast<int>(g) * 255) / a)
            );
            b = static_cast<uint8_t>(
              std::min(255, (static_cast<int>(b) * 255) / a)
            );
          }
          rgba[dst + 0] = r;
          rgba[dst + 1] = g;
          rgba[dst + 2] = b;
          rgba[dst + 3] = a;
        } else if (bitmap.pixel_mode == FT_PIXEL_MODE_GRAY) {
          uint8_t coverage = row[x];
          if (bitmap.num_grays > 1 && bitmap.num_grays != 256) {
            coverage = static_cast<uint8_t>(
              static_cast<uint32_t>(coverage) * 255 /
              (static_cast<uint32_t>(bitmap.num_grays) - 1)
            );
          }
          rgba[dst + 3] = coverage;
        } else if (bitmap.pixel_mode == FT_PIXEL_MODE_MONO) {
          rgba[dst + 3] = (row[x >> 3] & (0x80 >> (x & 7))) != 0 ? 255 : 0;
        } else {
          return nullptr;
        }
      }
    }

    uint32_t paddedWidth = bitmap.width + 2;
    uint32_t paddedHeight = bitmap.rows + 2;
    std::vector<uint8_t> paddedRgba(
      static_cast<size_t>(paddedWidth) * paddedHeight * 4, 0
    );
    for (uint32_t y = 0; y < paddedHeight; ++y) {
      uint32_t sourceY = static_cast<uint32_t>(std::clamp(
        static_cast<int>(y) - 1, 0, static_cast<int>(bitmap.rows) - 1
      ));
      for (uint32_t x = 0; x < paddedWidth; ++x) {
        uint32_t sourceX = static_cast<uint32_t>(std::clamp(
          static_cast<int>(x) - 1, 0, static_cast<int>(bitmap.width) - 1
        ));
        size_t src =
          (static_cast<size_t>(sourceY) * bitmap.width + sourceX) * 4;
        size_t dst = (static_cast<size_t>(y) * paddedWidth + x) * 4;
        paddedRgba[dst + 0] = rgba[src + 0];
        paddedRgba[dst + 1] = rgba[src + 1];
        paddedRgba[dst + 2] = rgba[src + 2];
        bool isPadding =
          x == 0 || y == 0 || x == paddedWidth - 1 || y == paddedHeight - 1;
        paddedRgba[dst + 3] = isPadding ? 0 : rgba[src + 3];
      }
    }

    if (
      packIntoPages(
        m_colorPages, TextureFilter::Linear, paddedWidth, paddedHeight,
        paddedRgba, info.atlasTexture, info.uv
      )
    ) {
      Vec2 atlasSize = info.atlasTexture->getSize();
      info.uv.u0 += 1.0f / atlasSize.x;
      info.uv.v0 += 1.0f / atlasSize.y;
      info.uv.u1 -= 1.0f / atlasSize.x;
      info.uv.v1 -= 1.0f / atlasSize.y;
      info.hasVisual = true;
      info.isColorBitmap = colorBitmap;
      info.isCoverageBitmap = !colorBitmap;
      float left = static_cast<float>(slot->bitmap_left) / referencePx;
      float top = static_cast<float>(slot->bitmap_top) / referencePx;
      float width = static_cast<float>(bitmap.width) / referencePx;
      float height = static_cast<float>(bitmap.rows) / referencePx;
      info.planeLeft = left;
      info.planeTop = top;
      info.planeRight = left + width;
      info.planeBottom = top - height;
    }
  }

  auto [inserted, _] = m_sizeGlyphs.emplace(key, std::move(info));
  return &inserted->second;
}

Font::ResolvedGlyph Font::resolveCodepoint(uint32_t codepoint) {
  if (const GlyphInfo *g = getOrCreateGlyph(codepoint)) {
    return {g, this};
  }
  for (auto &fb : m_fallbacks) {
    auto res = fb->resolveCodepoint(codepoint);
    if (res.glyph != nullptr) {
      return res;
    }
  }
  return {};
}

Font::ResolvedGlyph
Font::resolveCodepointAtSize(uint32_t codepoint, uint32_t pixelSize) {
  if (m_face != nullptr) {
    if (const GlyphInfo *g = getOrCreateGlyphAtSize(codepoint, pixelSize)) {
      return {g, this};
    }
    if (const GlyphInfo *g = getOrCreateGlyph(codepoint)) {
      return {g, this};
    }
  } else if (const GlyphInfo *g = getOrCreateGlyph(codepoint)) {
    return {g, this};
  }

  for (auto &fb : m_fallbacks) {
    auto res = fb->resolveCodepointAtSize(codepoint, pixelSize);
    if (res.glyph != nullptr) {
      return res;
    }
  }
  return {};
}

float Font::getKerning(
  uint32_t leftCp, uint32_t rightCp, const ResolvedGlyph &left,
  const ResolvedGlyph &right
) {
  if (left.ownerFont == nullptr || left.ownerFont != right.ownerFont) {
    return 0.0f;
  }
  Font *owner = left.ownerFont;
  uint64_t key = kerningKey(leftCp, rightCp);
  if (
    auto it = owner->m_kerningCache.find(key); it != owner->m_kerningCache.end()
  ) {
    return it->second;
  }

  float kernEm = 0.0f;
  if (
    owner->m_face != nullptr && FT_HAS_KERNING(owner->m_face) &&
    owner->m_isScalable && owner->m_face->units_per_EM > 0
  ) {
    FT_Vector delta{};
    FT_Get_Kerning(
      owner->m_face, left.glyph->ftGlyphIndex, right.glyph->ftGlyphIndex,
      FT_KERNING_UNSCALED, &delta
    );
    kernEm = static_cast<float>(delta.x) /
             static_cast<float>(owner->m_face->units_per_EM);
  }
  owner->m_kerningCache[key] = kernEm;
  return kernEm;
}

void Font::drawText(
  std::string_view text, Vec2 position, float fontSize, const Color &color,
  const Color &outlineColor, float outlineWidth, float maxWidth,
  float lineSpacing, TextAlign align, float layer
) {
  if (text.empty() || fontSize <= 0.0f) {
    return;
  }
  uint32_t pixelSize = std::max(1u, static_cast<uint32_t>(fontSize + 0.5f));

  struct PositionedGlyph {
    ResolvedGlyph resolved;
    float x = 0.0f;
    float y = 0.0f;
    size_t lineIndex = 0;
  };

  // Text is laid out every frame. Keep the temporary geometry per thread so
  // steady-state UI drawing does not allocate for each label.
  static thread_local std::vector<PositionedGlyph> laidOut;
  laidOut.clear();
  laidOut.reserve(text.size());
  static thread_local std::vector<float> lineWidths;
  lineWidths.clear();

  float penX = 0.0f;
  float baselineY = m_ascender * fontSize;
  float lineStep = m_lineHeight * fontSize * lineSpacing;
  size_t currentLine = 0;

  uint32_t prevCp = 0;
  ResolvedGlyph prevResolved{};

  size_t lastSpaceGlyphIdx = std::string::npos;
  size_t lastSpaceByteIdx = std::string::npos;

  size_t i = 0;
  while (i < text.size()) {
    size_t byteStart = i;
    uint32_t cp = decodeUtf8Next(text, i);

    if (isIgnoredControlOrSelector(cp)) {
      continue;
    }

    if (cp == '\n') {
      lineWidths.push_back(penX);
      penX = 0.0f;
      baselineY += lineStep;
      ++currentLine;
      prevCp = 0;
      prevResolved = {};
      lastSpaceGlyphIdx = std::string::npos;
      continue;
    }

    if (cp == '\t') {
      ResolvedGlyph space = resolveCodepointAtSize(' ', pixelSize);
      float tabAdv =
        (space.glyph ? space.glyph->advance : 0.25f) * 4.0f * fontSize;
      penX += tabAdv;
      prevCp = 0;
      prevResolved = {};
      continue;
    }

    ResolvedGlyph rg = resolveCodepointAtSize(cp, pixelSize);
    if (rg.glyph == nullptr) {
      rg = resolveCodepointAtSize('?', pixelSize);
      if (rg.glyph == nullptr) {
        continue;
      }
    }

    float kern = (prevCp != 0)
                   ? getKerning(prevCp, cp, prevResolved, rg) * fontSize
                   : 0.0f;
    float adv = rg.glyph->advance * fontSize;

    if (cp == ' ') {
      lastSpaceGlyphIdx = laidOut.size();
      lastSpaceByteIdx = i;
    }

    if (maxWidth > 0.0f && penX + kern + adv > maxWidth && penX > 0.0f) {
      if (lastSpaceGlyphIdx != std::string::npos) {
        // Wrap cleanly at the last space
        float trimWidth = laidOut[lastSpaceGlyphIdx].x;
        lineWidths.push_back(trimWidth);
        laidOut.resize(lastSpaceGlyphIdx);
        i = lastSpaceByteIdx;
        lastSpaceGlyphIdx = std::string::npos;
        penX = 0.0f;
        baselineY += lineStep;
        ++currentLine;
        prevCp = 0;
        prevResolved = {};
        continue;
      } else {
        // Hard wrap mid-word
        lineWidths.push_back(penX);
        penX = 0.0f;
        baselineY += lineStep;
        ++currentLine;
        kern = 0.0f;
      }
    }

    penX += kern;

    if (rg.glyph->hasVisual) {
      laidOut.push_back(
        PositionedGlyph{
          .resolved = rg,
          .x = penX,
          .y = baselineY,
          .lineIndex = currentLine,
        }
      );
    }

    penX += adv;
    prevCp = cp;
    prevResolved = rg;
  }
  lineWidths.push_back(penX);

  for (const auto &pg : laidOut) {
    float alignOffset = 0.0f;
    if (align != TextAlign::Left && pg.lineIndex < lineWidths.size()) {
      float lw = lineWidths[pg.lineIndex];
      float refW = maxWidth > 0.0f ? maxWidth : lw;
      if (align == TextAlign::Center) {
        alignOffset = (refW - lw) * 0.5f;
      } else if (align == TextAlign::Right) {
        alignOffset = refW - lw;
      }
    }

    const GlyphInfo *g = pg.resolved.glyph;
    float x0 = position.x + alignOffset + pg.x + g->planeLeft * fontSize;
    float x1 = position.x + alignOffset + pg.x + g->planeRight * fontSize;
    float y0 = position.y + pg.y - g->planeTop * fontSize;
    float y1 = position.y + pg.y - g->planeBottom * fontSize;

    DrawInstanceData inst;
    inst.pos = {x0, y0};
    inst.size = {x1 - x0, y1 - y0};
    inst.uvMin = {g->uv.u0, g->uv.v0};
    inst.uvMax = {g->uv.u1, g->uv.v1};
    inst.textureIndex =
      g->atlasTexture ? g->atlasTexture->getBindlessIndex() : 0u;

    if (g->isColorBitmap) {
      // Preserve emoji colors while respecting caller alpha
      inst.color = {1.0f, 1.0f, 1.0f, color.a};
      inst.mode = static_cast<uint32_t>(RenderMode::Sprite);
    } else if (g->isCoverageBitmap) {
      inst.color = color;
      inst.borderColor = outlineColor;
      inst.borderWidth = outlineWidth;
      inst.mode = static_cast<uint32_t>(RenderMode::BitmapText);
    } else {
      inst.color = color;
      inst.borderColor = outlineColor;
      inst.borderWidth = outlineWidth;
      inst.pxRange = g->hasTrueDistance ? -g->pxRange : g->pxRange;
      inst.mode = static_cast<uint32_t>(RenderMode::MSDFText);
    }

    detail::activeRenderer().submitInstance(inst, layer);
  }
}

Vec2 Font::measureText(
  std::string_view text, float fontSize, float maxWidth, float lineSpacing
) {
  if (text.empty() || fontSize <= 0.0f) {
    return {0.0f, 0.0f};
  }

  float penX = 0.0f;
  float maxLineW = 0.0f;
  uint32_t lines = 1;
  uint32_t prevCp = 0;
  ResolvedGlyph prevResolved{};

  size_t i = 0;
  while (i < text.size()) {
    uint32_t cp = decodeUtf8Next(text, i);
    if (isIgnoredControlOrSelector(cp)) {
      continue;
    }
    if (cp == '\n') {
      maxLineW = std::max(maxLineW, penX);
      penX = 0.0f;
      ++lines;
      prevCp = 0;
      prevResolved = {};
      continue;
    }
    if (cp == '\t') {
      ResolvedGlyph space = resolveCodepoint(' ');
      penX += (space.glyph ? space.glyph->advance : 0.25f) * 4.0f * fontSize;
      prevCp = 0;
      prevResolved = {};
      continue;
    }

    ResolvedGlyph rg = resolveCodepoint(cp);
    if (rg.glyph == nullptr) {
      continue;
    }
    float kern = (prevCp != 0)
                   ? getKerning(prevCp, cp, prevResolved, rg) * fontSize
                   : 0.0f;
    float adv = rg.glyph->advance * fontSize;
    if (maxWidth > 0.0f && penX + kern + adv > maxWidth && penX > 0.0f) {
      maxLineW = std::max(maxLineW, penX);
      penX = adv;
      ++lines;
    } else {
      penX += kern + adv;
    }
    prevCp = cp;
    prevResolved = rg;
  }

  maxLineW = std::max(maxLineW, penX);
  float totalH =
    (m_ascender - m_descender) * fontSize +
    static_cast<float>(lines - 1) * (m_lineHeight * fontSize * lineSpacing);
  return {maxLineW, totalH};
}

} // namespace cass::engine
