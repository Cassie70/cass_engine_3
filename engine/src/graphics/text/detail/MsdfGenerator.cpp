module;
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_OUTLINE_H
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <msdfgen.h>
#include <vector>

module cass.engine.graphics.text.detail.msdf_generator;

namespace cass::engine {

namespace {

struct FtContext {
  msdfgen::Point2 position;
  msdfgen::Shape *shape = nullptr;
  msdfgen::Contour *contour = nullptr;
  double scale = 1.0;

  msdfgen::Point2 toPoint(const FT_Vector *v) const {
    return msdfgen::Point2(
      static_cast<double>(v->x) * scale, static_cast<double>(v->y) * scale
    );
  }
};

int ftMoveTo(const FT_Vector *to, void *user) {
  auto *ctx = static_cast<FtContext *>(user);
  if (!(ctx->contour && ctx->contour->edges.empty())) {
    ctx->contour = &ctx->shape->addContour();
  }
  ctx->position = ctx->toPoint(to);
  return 0;
}

int ftLineTo(const FT_Vector *to, void *user) {
  auto *ctx = static_cast<FtContext *>(user);
  msdfgen::Point2 endpoint = ctx->toPoint(to);
  if (endpoint != ctx->position) {
    ctx->contour->addEdge(msdfgen::EdgeHolder(ctx->position, endpoint));
    ctx->position = endpoint;
  }
  return 0;
}

int ftConicTo(const FT_Vector *control, const FT_Vector *to, void *user) {
  auto *ctx = static_cast<FtContext *>(user);
  msdfgen::Point2 ctrl = ctx->toPoint(control);
  msdfgen::Point2 endpoint = ctx->toPoint(to);
  if (endpoint != ctx->position) {
    ctx->contour->addEdge(msdfgen::EdgeHolder(ctx->position, ctrl, endpoint));
    ctx->position = endpoint;
  }
  return 0;
}

int ftCubicTo(
  const FT_Vector *c1, const FT_Vector *c2, const FT_Vector *to, void *user
) {
  auto *ctx = static_cast<FtContext *>(user);
  msdfgen::Point2 p1 = ctx->toPoint(c1);
  msdfgen::Point2 p2 = ctx->toPoint(c2);
  msdfgen::Point2 endpoint = ctx->toPoint(to);
  if (endpoint != ctx->position) {
    ctx->contour->addEdge(
      msdfgen::EdgeHolder(ctx->position, p1, p2, endpoint)
    );
    ctx->position = endpoint;
  }
  return 0;
}

uint8_t floatToByte(float v) {
  int i = static_cast<int>(std::round(std::clamp(v, 0.0f, 1.0f) * 255.0f));
  return static_cast<uint8_t>(std::clamp(i, 0, 255));
}

} // namespace

std::vector<uint8_t> MsdfGenerator::generateFromFace(
  FT_Face face, uint32_t width, uint32_t height, double scale,
  double translateX, double translateY, double pxRange
) {
  std::vector<uint8_t> rgba(static_cast<size_t>(width) * height * 4, 0);
  if (face == nullptr || face->glyph == nullptr || width == 0 || height == 0) {
    return rgba;
  }

  msdfgen::Shape shape;
  FtContext ctx;
  ctx.shape = &shape;
  ctx.scale = scale;

  FT_Outline_Funcs funcs{};
  funcs.move_to = &ftMoveTo;
  funcs.line_to = &ftLineTo;
  funcs.conic_to = &ftConicTo;
  funcs.cubic_to = &ftCubicTo;

  FT_Outline_Decompose(&face->glyph->outline, &funcs, &ctx);
  if (!shape.contours.empty() && shape.contours.back().edges.empty()) {
    shape.contours.pop_back();
  }
  if (shape.contours.empty()) {
    return rgba;
  }

  shape.normalize();
  msdfgen::edgeColoringSimple(shape, 3.0);

  msdfgen::Bitmap<float, 4> mtsdf(
    static_cast<int>(width), static_cast<int>(height)
  );
  msdfgen::SDFTransformation projection(
    msdfgen::Projection(
      msdfgen::Vector2(1.0, 1.0), msdfgen::Vector2(translateX, translateY)
    ),
    msdfgen::Range(pxRange)
  );
  msdfgen::generateMTSDF(mtsdf, shape, projection);

  // Flip Y: msdfgen stores row 0 at bottom, GPU atlas stores row 0 at top.
  for (uint32_t py = 0; py < height; ++py) {
    uint32_t srcY = height - 1 - py;
    for (uint32_t px = 0; px < width; ++px) {
      const float *src = mtsdf(static_cast<int>(px), static_cast<int>(srcY));
      size_t dst = (static_cast<size_t>(py) * width + px) * 4;
      rgba[dst + 0] = floatToByte(src[0]);
      rgba[dst + 1] = floatToByte(src[1]);
      rgba[dst + 2] = floatToByte(src[2]);
      rgba[dst + 3] = floatToByte(src[3]);
    }
  }

  return rgba;
}

} // namespace cass::engine
