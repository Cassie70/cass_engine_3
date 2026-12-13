module;
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_OUTLINE_H
#include <cass/linear/cass_linear.hpp>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

module cass.engine.graphics.text.msdf_generator;

namespace cass::engine {

namespace {

using Vec2d = cass::linear::Vector2<double>;

constexpr double kPi = 3.14159265358979323846;

enum EdgeColor : uint8_t {
  COLOR_NONE = 0,
  COLOR_RED = 1,
  COLOR_GREEN = 2,
  COLOR_BLUE = 4,
  COLOR_YELLOW = COLOR_RED | COLOR_GREEN,
  COLOR_CYAN = COLOR_GREEN | COLOR_BLUE,
  COLOR_MAGENTA = COLOR_RED | COLOR_BLUE,
  COLOR_WHITE = COLOR_RED | COLOR_GREEN | COLOR_BLUE,
};

struct SignedDist {
  double dist = -1e30;
  double dot = 1.0;

  bool isCloserThan(const SignedDist &other) const {
    double da = std::abs(dist);
    double db = std::abs(other.dist);
    return da < db || (da == db && dot < other.dot);
  }
};

struct EdgeSegment {
  enum class Type { Linear, Quadratic };
  Type type = Type::Linear;
  Vec2d p[3];
  EdgeColor color = COLOR_WHITE;

  Vec2d point(double t) const {
    if (type == Type::Linear) {
      return p[0] * (1.0 - t) + p[1] * t;
    }
    double u = 1.0 - t;
    return p[0] * (u * u) + p[1] * (2.0 * u * t) + p[2] * (t * t);
  }

  Vec2d direction(double t) const {
    if (type == Type::Linear) {
      return p[1] - p[0];
    }
    Vec2d d = (p[1] - p[0]) * (1.0 - t) + (p[2] - p[1]) * t;
    if (d.x == 0.0 && d.y == 0.0) {
      return p[2] - p[0];
    }
    return d;
  }

  static double cross2(const Vec2d &a, const Vec2d &b) {
    return a.x * b.y - a.y * b.x;
  }

  SignedDist signedDistance(const Vec2d &origin, double &outParam) const {
    if (type == Type::Linear) {
      Vec2d aq = origin - p[0];
      Vec2d ab = p[1] - p[0];
      double abLenSq = ab.dot(ab);
      if (abLenSq < 1e-18) {
        outParam = 0.0;
        double d = aq.magnitude();
        return {-d, 1.0};
      }
      double param = aq.dot(ab) / abLenSq;
      outParam = param;
      Vec2d eq = (param > 0.5 ? p[1] : p[0]) - origin;
      double endpointDist = eq.magnitude();
      if (param > 0.0 && param < 1.0) {
        Vec2d n(ab.y, -ab.x);
        double nLen = std::sqrt(abLenSq);
        double orthoDist = aq.dot(Vec2d(n.x / nLen, n.y / nLen));
        if (std::abs(orthoDist) < endpointDist) {
          return {orthoDist, 0.0};
        }
      }
      Vec2d abDir = ab * (1.0 / std::sqrt(abLenSq));
      Vec2d eqDir = eq.normalize();
      double sign = cross2(aq, ab) >= 0.0 ? 1.0 : -1.0;
      double dotVal = std::abs(abDir.dot(eqDir));
      return {sign * endpointDist, dotVal};
    }

    // Quadratic Bezier closest point via depressed cubic
    Vec2d qa = p[0] - origin;
    Vec2d ab = p[1] - p[0];
    Vec2d br = p[2] - p[1] - ab;

    double a = br.dot(br);
    double b = 3.0 * ab.dot(br);
    double c = 2.0 * ab.dot(ab) + qa.dot(br);
    double d = qa.dot(ab);

    double roots[3];
    int rootCount = 0;

    if (std::abs(a) < 1e-14) {
      if (std::abs(b) < 1e-14) {
        if (std::abs(c) > 1e-14) {
          roots[rootCount++] = -d / c;
        }
      } else {
        double disc = c * c - 4.0 * b * d;
        if (disc >= 0.0) {
          double s = std::sqrt(disc);
          roots[rootCount++] = (-c + s) / (2.0 * b);
          roots[rootCount++] = (-c - s) / (2.0 * b);
        }
      }
    } else {
      double bNorm = b / a;
      double cNorm = c / a;
      double dNorm = d / a;

      double p3 = (3.0 * cNorm - bNorm * bNorm) / 3.0;
      double q2 =
        (2.0 * bNorm * bNorm * bNorm - 9.0 * bNorm * cNorm + 27.0 * dNorm) /
        27.0;
      double disc = (q2 * q2) / 4.0 + (p3 * p3 * p3) / 27.0;

      if (disc > 0.0) {
        double s = std::sqrt(disc);
        double u = std::cbrt(-q2 * 0.5 + s);
        double v = std::cbrt(-q2 * 0.5 - s);
        roots[rootCount++] = u + v - bNorm / 3.0;
      } else if (disc == 0.0) {
        double u = std::cbrt(-q2 * 0.5);
        roots[rootCount++] = 2.0 * u - bNorm / 3.0;
        roots[rootCount++] = -u - bNorm / 3.0;
      } else {
        double r = std::sqrt(-(p3 * p3 * p3) / 27.0);
        double phi = std::acos(std::clamp(-q2 / (2.0 * r), -1.0, 1.0));
        double m = 2.0 * std::cbrt(r);
        roots[rootCount++] = m * std::cos(phi / 3.0) - bNorm / 3.0;
        roots[rootCount++] =
          m * std::cos((phi + 2.0 * kPi) / 3.0) - bNorm / 3.0;
        roots[rootCount++] =
          m * std::cos((phi + 4.0 * kPi) / 3.0) - bNorm / 3.0;
      }
    }

    Vec2d epDir0 = direction(0.0);
    double minDist = (cross2(epDir0, qa) >= 0.0 ? 1.0 : -1.0) * qa.magnitude();
    outParam = -(qa.dot(epDir0)) / std::max(epDir0.dot(epDir0), 1e-18);

    Vec2d epDir1 = direction(1.0);
    Vec2d p2o = p[2] - origin;
    double d1 = p2o.magnitude();
    if (d1 < std::abs(minDist)) {
      minDist = (cross2(epDir1, p2o) >= 0.0 ? 1.0 : -1.0) * d1;
      outParam =
        ((origin - p[1]).dot(epDir1)) / std::max(epDir1.dot(epDir1), 1e-18);
    }

    for (int i = 0; i < rootCount; ++i) {
      double t = roots[i];
      if (t > 0.0 && t < 1.0) {
        Vec2d qe = point(t) - origin;
        double dist = qe.magnitude();
        if (dist <= std::abs(minDist)) {
          Vec2d dir = ab + br * t;
          minDist = (cross2(dir, qe) >= 0.0 ? 1.0 : -1.0) * dist;
          outParam = t;
        }
      }
    }

    if (outParam >= 0.0 && outParam <= 1.0) {
      return {minDist, 0.0};
    }
    if (outParam < 0.5) {
      Vec2d d0 = epDir0.normalize();
      Vec2d q0 = qa.normalize();
      return {minDist, std::abs(d0.dot(q0))};
    }
    Vec2d d1n = epDir1.normalize();
    Vec2d q1 = (p[2] - origin).normalize();
    return {minDist, std::abs(d1n.dot(q1))};
  }

  double distanceToPseudoDistance(
    const SignedDist &sd, const Vec2d &origin, double param
  ) const {
    if (param >= 0.0 && param <= 1.0) {
      return sd.dist;
    }
    Vec2d dir = direction(param < 0.0 ? 0.0 : 1.0).normalize();
    Vec2d aq = origin - (param < 0.0 ? p[0] : p[2]);
    double ts = aq.dot(dir);
    if ((param < 0.0 && ts < 0.0) || (param > 1.0 && ts > 0.0)) {
      double pseudoDist = cross2(aq, dir);
      if (std::abs(pseudoDist) <= std::abs(sd.dist)) {
        return pseudoDist;
      }
    }
    return sd.dist;
  }

  int scanlineCrossings(double y, double x) const {
    if (type == Type::Linear) {
      double y0 = p[0].y;
      double y1 = p[1].y;
      if ((y0 <= y && y1 > y) || (y1 <= y && y0 > y)) {
        double t = (y - y0) / (y1 - y0);
        double xInt = p[0].x + t * (p[1].x - p[0].x);
        if (xInt > x) {
          return (y1 > y0) ? 1 : -1;
        }
      }
      return 0;
    }

    // Quadratic: (p0.y - 2*p1.y + p2.y) t^2 + 2*(p1.y - p0.y) t + (p0.y - y) =
    // 0 Subdivide into 4 linear chords for rock-solid scanline winding
    int winding = 0;
    Vec2d prev = p[0];
    for (int i = 1; i <= 4; ++i) {
      Vec2d curr = point(static_cast<double>(i) * 0.25);
      double y0 = prev.y;
      double y1 = curr.y;
      if ((y0 <= y && y1 > y) || (y1 <= y && y0 > y)) {
        double t = (y - y0) / (y1 - y0);
        double xInt = prev.x + t * (curr.x - prev.x);
        if (xInt > x) {
          winding += (y1 > y0) ? 1 : -1;
        }
      }
      prev = curr;
    }
    return winding;
  }
};

struct Contour {
  std::vector<EdgeSegment> edges;
};

struct OutlineBuilder {
  std::vector<Contour> contours;
  Vec2d currentPos{0.0, 0.0};
  double scale = 1.0;

  Vec2d toScaled(const FT_Vector *v) const {
    return Vec2d(
      static_cast<double>(v->x) * scale, static_cast<double>(v->y) * scale
    );
  }

  static int moveTo(const FT_Vector *to, void *user) {
    auto *b = static_cast<OutlineBuilder *>(user);
    b->contours.emplace_back();
    b->currentPos = b->toScaled(to);
    return 0;
  }

  static int lineTo(const FT_Vector *to, void *user) {
    auto *b = static_cast<OutlineBuilder *>(user);
    Vec2d p1 = b->toScaled(to);
    if ((p1 - b->currentPos).magnitude() > 1e-9) {
      EdgeSegment seg;
      seg.type = EdgeSegment::Type::Linear;
      seg.p[0] = b->currentPos;
      seg.p[1] = p1;
      b->contours.back().edges.push_back(seg);
      b->currentPos = p1;
    }
    return 0;
  }

  static int
  conicTo(const FT_Vector *control, const FT_Vector *to, void *user) {
    auto *b = static_cast<OutlineBuilder *>(user);
    Vec2d c = b->toScaled(control);
    Vec2d p2 = b->toScaled(to);
    EdgeSegment seg;
    seg.type = EdgeSegment::Type::Quadratic;
    seg.p[0] = b->currentPos;
    seg.p[1] = c;
    seg.p[2] = p2;
    b->contours.back().edges.push_back(seg);
    b->currentPos = p2;
    return 0;
  }

  static int cubicTo(
    const FT_Vector *c1, const FT_Vector *c2, const FT_Vector *to, void *user
  ) {
    auto *b = static_cast<OutlineBuilder *>(user);
    Vec2d p0 = b->currentPos;
    Vec2d p1 = b->toScaled(c1);
    Vec2d p2 = b->toScaled(c2);
    Vec2d p3 = b->toScaled(to);

    // Midpoint cubic-to-quadratic approximation (2 quadratics)
    Vec2d mid = (p0 + p1 * 3.0 + p2 * 3.0 + p3) * 0.125;
    Vec2d q1c = (p0 + p1 * 3.0) * 0.25;
    Vec2d q2c = (p2 * 3.0 + p3) * 0.25;

    EdgeSegment s1;
    s1.type = EdgeSegment::Type::Quadratic;
    s1.p[0] = p0;
    s1.p[1] = q1c;
    s1.p[2] = mid;
    b->contours.back().edges.push_back(s1);

    EdgeSegment s2;
    s2.type = EdgeSegment::Type::Quadratic;
    s2.p[0] = mid;
    s2.p[1] = q2c;
    s2.p[2] = p3;
    b->contours.back().edges.push_back(s2);

    b->currentPos = p3;
    return 0;
  }
};

bool isCorner(const Vec2d &aDir, const Vec2d &bDir, double crossThreshold) {
  Vec2d a = aDir.normalize();
  Vec2d b = bDir.normalize();
  double d = a.dot(b);
  double c = EdgeSegment::cross2(a, b);
  return d <= 0.0 || std::abs(c) > crossThreshold;
}

void colorContours(std::vector<Contour> &contours) {
  constexpr double kCrossThreshold = 0.14112; // sin(3.0 rad)
  constexpr EdgeColor kPalette[3] = {
    COLOR_MAGENTA,
    COLOR_YELLOW,
    COLOR_CYAN,
  };

  for (auto &contour : contours) {
    if (contour.edges.empty()) {
      continue;
    }
    if (contour.edges.size() == 1) {
      contour.edges[0].color = COLOR_WHITE;
      continue;
    }

    std::vector<size_t> corners;
    size_t n = contour.edges.size();
    Vec2d prevDir = contour.edges.back().direction(1.0);
    for (size_t i = 0; i < n; ++i) {
      Vec2d curDir = contour.edges[i].direction(0.0);
      if (isCorner(prevDir, curDir, kCrossThreshold)) {
        corners.push_back(i);
      }
      prevDir = contour.edges[i].direction(1.0);
    }

    if (corners.empty()) {
      // Smooth loop: cycle palette across edges
      for (size_t i = 0; i < n; ++i) {
        contour.edges[i].color = kPalette[i % 3];
      }
    } else if (corners.size() == 1) {
      size_t start = corners[0];
      for (size_t k = 0; k < n; ++k) {
        size_t idx = (start + k) % n;
        contour.edges[idx].color = (k == 0) ? COLOR_MAGENTA : COLOR_YELLOW;
      }
    } else {
      size_t cornerIdx = 0;
      uint32_t colorIdx = 0;
      size_t start = corners[0];
      for (size_t k = 0; k < n; ++k) {
        size_t idx = (start + k) % n;
        if (
          k > 0 && cornerIdx + 1 < corners.size() &&
          idx == corners[cornerIdx + 1]
        ) {
          ++cornerIdx;
          colorIdx = (colorIdx + 1) % 3;
          // Ensure last segment before wrapping doesn't match first segment
          // color
          if (cornerIdx + 1 == corners.size() && colorIdx == 0) {
            colorIdx = 2;
          }
        }
        contour.edges[idx].color = kPalette[colorIdx];
      }
    }
  }
}

uint8_t encodeDistance(double signedDist, double pxRange) {
  double norm = 0.5 + signedDist / pxRange;
  int v = static_cast<int>(std::round(std::clamp(norm, 0.0, 1.0) * 255.0));
  return static_cast<uint8_t>(std::clamp(v, 0, 255));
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

  OutlineBuilder builder;
  builder.scale = scale;

  FT_Outline_Funcs funcs{};
  funcs.move_to = OutlineBuilder::moveTo;
  funcs.line_to = OutlineBuilder::lineTo;
  funcs.conic_to = OutlineBuilder::conicTo;
  funcs.cubic_to = OutlineBuilder::cubicTo;

  FT_Outline_Decompose(&face->glyph->outline, &funcs, &builder);

  // Remove empty contours
  std::erase_if(builder.contours, [](const Contour &c) {
    return c.edges.empty();
  });

  if (builder.contours.empty()) {
    return rgba;
  }

  colorContours(builder.contours);

  const FT_Orientation orientation =
    FT_Outline_Get_Orientation(&face->glyph->outline);
  const double orientationSign =
    (orientation == FT_ORIENTATION_POSTSCRIPT) ? -1.0 : 1.0;

  for (uint32_t py = 0; py < height; ++py) {
    // Image top row (py = 0) corresponds to top of glyph (highest Y in font
    // space)
    double fy = static_cast<double>(height - 1 - py) + 0.5 - translateY;
    for (uint32_t px = 0; px < width; ++px) {
      double fx = static_cast<double>(px) + 0.5 - translateX;
      Vec2d p(fx, fy);

      SignedDist minR, minG, minB, minTrue;
      const EdgeSegment *edgeR = nullptr;
      const EdgeSegment *edgeG = nullptr;
      const EdgeSegment *edgeB = nullptr;
      double paramR = 0.0, paramG = 0.0, paramB = 0.0;
      int winding = 0;

      for (const auto &contour : builder.contours) {
        for (const auto &edge : contour.edges) {
          winding += edge.scanlineCrossings(fy, fx);

          double param = 0.0;
          SignedDist sd = edge.signedDistance(p, param);

          if (sd.isCloserThan(minTrue)) {
            minTrue = sd;
          }
          if ((edge.color & COLOR_RED) && sd.isCloserThan(minR)) {
            minR = sd;
            edgeR = &edge;
            paramR = param;
          }
          if ((edge.color & COLOR_GREEN) && sd.isCloserThan(minG)) {
            minG = sd;
            edgeG = &edge;
            paramG = param;
          }
          if ((edge.color & COLOR_BLUE) && sd.isCloserThan(minB)) {
            minB = sd;
            edgeB = &edge;
            paramB = param;
          }
        }
      }

      double dR = edgeR ? orientationSign *
                            edgeR->distanceToPseudoDistance(minR, p, paramR)
                        : -pxRange;
      double dG = edgeG ? orientationSign *
                            edgeG->distanceToPseudoDistance(minG, p, paramG)
                        : -pxRange;
      double dB = edgeB ? orientationSign *
                            edgeB->distanceToPseudoDistance(minB, p, paramB)
                        : -pxRange;
      bool inside = (winding != 0);
      double dA = inside ? std::abs(minTrue.dist) : -std::abs(minTrue.dist);

      // Far from edges, synchronize MSDF channels with nonzero winding to avoid
      // stray pseudo-distance artifacts on self-intersecting outlines
      if (std::abs(minTrue.dist) > pxRange * 0.6) {
        dR = inside ? std::abs(dR) : -std::abs(dR);
        dG = inside ? std::abs(dG) : -std::abs(dG);
        dB = inside ? std::abs(dB) : -std::abs(dB);
      }

      size_t idx = (static_cast<size_t>(py) * width + px) * 4;
      rgba[idx + 0] = encodeDistance(dR, pxRange);
      rgba[idx + 1] = encodeDistance(dG, pxRange);
      rgba[idx + 2] = encodeDistance(dB, pxRange);
      rgba[idx + 3] = encodeDistance(dA, pxRange);
    }
  }

  return rgba;
}

} // namespace cass::engine
