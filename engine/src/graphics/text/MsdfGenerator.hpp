#pragma once

#include <cass/linear/cass_linear.hpp>
#include <cstdint>
#include <vector>

struct FT_FaceRec_;
using FT_Face = FT_FaceRec_ *;

namespace cass::engine {

class MsdfGenerator {
public:
  /// Generates an RGBA8 MTSDF bitmap (RGB = multi-channel SDF, A = true SDF)
  /// from the currently loaded glyph outline in `face`.
  /// `scale` maps font units -> bitmap pixels.
  /// `offsetX`, `offsetY` translate font-unit origin into bitmap pixel space (Y up in font space, flipped to image space).
  static std::vector<uint8_t> generateFromFace(
    FT_Face face, uint32_t width, uint32_t height, double scale,
    double translateX, double translateY, double pxRange
  );
};

} // namespace cass::engine
