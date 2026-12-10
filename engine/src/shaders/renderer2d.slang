struct DrawInstanceData {
  float2 pos;
  float2 size;
  float2 uvMin;
  float2 uvMax;
  float4 color;
  float4 borderColor;
  float2 pivot;
  float rotation;
  float cornerRadius;
  float borderWidth;
  float pxRange;
  uint textureIndex;
  uint mode; // 0 = Sprite/ColorBitmap, 1 = RectSDF/LineSDF, 2 = CircleSDF, 3 =
             // MSDFText
};

struct PushConstants {
  row_major float4x4 viewProj;
  uint instanceOffset;
};

[[vk::push_constant]]
PushConstants pc;

[[vk::binding(0, 0)]]
Sampler2D textures[];

[[vk::binding(0, 1)]]
StructuredBuffer<DrawInstanceData> instances;

struct VertexOutput {
  float4 sv_position : SV_Position;
  float2 uv : TEXCOORD0;
  float2 localCentered : TEXCOORD1;
  nointerpolation uint instanceIndex : INSTANCE_ID;
};

static const float2 kQuadCorners[6] = { float2(0.0, 0.0), float2(1.0, 0.0),
                                        float2(1.0, 1.0), float2(0.0, 0.0),
                                        float2(1.0, 1.0), float2(0.0, 1.0) };

[shader("vertex")]
VertexOutput vertMain(uint vid: SV_VertexID, uint iid: SV_InstanceID) {
  uint instanceIndex = iid + pc.instanceOffset;
  DrawInstanceData inst = instances[instanceIndex];
  float2 corner = kQuadCorners[vid];

  float2 localPos = (corner - inst.pivot) * inst.size;
  float c = cos(inst.rotation);
  float s = sin(inst.rotation);
  float2 rotated =
    float2(localPos.x * c - localPos.y * s, localPos.x * s + localPos.y * c);
  float2 worldPos = inst.pos + rotated;

  VertexOutput output;
  output.sv_position = mul(pc.viewProj, float4(worldPos, 0.0, 1.0));
  output.uv = lerp(inst.uvMin, inst.uvMax, corner);
  output.localCentered = (corner - 0.5) * inst.size;
  output.instanceIndex = instanceIndex;
  return output;
}

float sdRoundedBox(float2 p, float2 b, float r) {
  float2 q = abs(p) - b + r;
  return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - r;
}

float sdEllipseApprox(float2 p, float2 ab) {
  float2 invAB = 1.0 / max(ab, float2(1e-4));
  float2 q = p * invAB;
  float lenQ = length(q);
  if (lenQ < 1e-5) {
    return -min(ab.x, ab.y);
  }
  float2 grad = q * invAB;
  return (lenQ - 1.0) / max(length(grad), 1e-5);
}

float median(float r, float g, float b) {
  return max(min(r, g), min(max(r, g), b));
}

[shader("fragment")]
float4 fragMain(VertexOutput input) : SV_Target {
  DrawInstanceData inst = instances[input.instanceIndex];

  // Mode 0: Sprite / RGBA Color Emoji
  if (inst.mode == 0u) {
    float4 texColor =
      textures[NonUniformResourceIndex(inst.textureIndex)].Sample(input.uv);
    float4 result = texColor * inst.color;
    if (inst.cornerRadius > 0.0) {
      float2 halfSize = inst.size * 0.5;
      float r = min(inst.cornerRadius, min(halfSize.x, halfSize.y));
      float dist = sdRoundedBox(input.localCentered, halfSize, r);
      float aa = max(length(fwidth(input.localCentered)) * 0.7071, 0.5);
      result.a *= smoothstep(0.0, -aa, dist);
    }
    if (result.a <= 0.001) {
      discard;
    }
    return result;
  }

  // Mode 1: SDF Rounded Rectangle / Capsule Line
  if (inst.mode == 1u) {
    float2 halfSize = inst.size * 0.5;
    float r = min(inst.cornerRadius, min(halfSize.x, halfSize.y));
    float dist = sdRoundedBox(input.localCentered, halfSize, r);
    float aa = max(length(fwidth(input.localCentered)) * 0.7071, 0.5);

    float outerAlpha = smoothstep(0.0, -aa, dist);
    if (outerAlpha <= 0.001) {
      discard;
    }

    if (inst.borderWidth > 0.0 && inst.borderColor.a > 0.0) {
      float innerAlpha = smoothstep(0.0, -aa, dist + inst.borderWidth);
      float4 fillCol = float4(inst.color.rgb, inst.color.a * innerAlpha);
      float4 borderCol =
        float4(inst.borderColor.rgb, inst.borderColor.a * outerAlpha);
      return lerp(borderCol, fillCol, innerAlpha);
    }

    return float4(inst.color.rgb, inst.color.a * outerAlpha);
  }

  // Mode 2: SDF Circle / Ellipse
  if (inst.mode == 2u) {
    float2 halfSize = inst.size * 0.5;
    float dist = sdEllipseApprox(input.localCentered, halfSize);
    float aa = max(length(fwidth(input.localCentered)) * 0.7071, 0.5);

    float outerAlpha = smoothstep(0.0, -aa, dist);
    if (outerAlpha <= 0.001) {
      discard;
    }

    if (inst.borderWidth > 0.0 && inst.borderColor.a > 0.0) {
      float innerAlpha = smoothstep(0.0, -aa, dist + inst.borderWidth);
      float4 fillCol = float4(inst.color.rgb, inst.color.a * innerAlpha);
      float4 borderCol =
        float4(inst.borderColor.rgb, inst.borderColor.a * outerAlpha);
      return lerp(borderCol, fillCol, innerAlpha);
    }

    return float4(inst.color.rgb, inst.color.a * outerAlpha);
  }

  if (inst.mode == 4u) {
    float coverage =
      textures[NonUniformResourceIndex(inst.textureIndex)].Sample(input.uv).a;
    float coverageGradient = length(float2(ddx(coverage), ddy(coverage)));
    float signedDistance = (coverage - 0.5) / max(coverageGradient, 1e-5);
    float fillAlpha = smoothstep(-0.5, 0.5, signedDistance);

    if (inst.borderWidth > 0.0 && inst.borderColor.a > 0.0) {
      float outlineAlpha =
        smoothstep(-0.5, 0.5, signedDistance + inst.borderWidth);
      if (outlineAlpha <= 0.001) {
        discard;
      }
      float4 outlineColor =
        float4(inst.borderColor.rgb, inst.borderColor.a * outlineAlpha);
      float4 fillColor = float4(inst.color.rgb, inst.color.a * fillAlpha);
      return lerp(outlineColor, fillColor, fillAlpha);
    }

    if (fillAlpha <= 0.001) {
      discard;
    }
    return float4(inst.color.rgb, inst.color.a * fillAlpha);
  }

  // Mode 3: MSDF Text (with optional outline)
  uint texW = 1;
  uint texH = 1;
  textures[NonUniformResourceIndex(inst.textureIndex)].GetDimensions(
    texW, texH
  );
  float pxRange = abs(inst.pxRange);
  float2 unitRange = float2(pxRange) / float2(float(texW), float(texH));
  float2 screenTexSize = float2(1.0) / max(fwidth(input.uv), float2(1e-6));
  float screenPxRange = max(0.5 * dot(unitRange, screenTexSize), 1.0);

  float4 msd =
    textures[NonUniformResourceIndex(inst.textureIndex)].Sample(input.uv);
  float sd = inst.pxRange < 0.0 ? msd.a : median(msd.r, msd.g, msd.b);
  float screenPxDistance = screenPxRange * (sd - 0.5);
  float fillAlpha = clamp(screenPxDistance + 0.5, 0.0, 1.0);

  if (inst.borderWidth > 0.0 && inst.borderColor.a > 0.0) {
    float outlineOffset = inst.borderWidth / max(pxRange, 1.0);
    float outlineDist = screenPxRange * (sd - 0.5 + outlineOffset);
    float outlineAlpha = clamp(outlineDist + 0.5, 0.0, 1.0);
    if (outlineAlpha <= 0.001) {
      discard;
    }
    float4 outCol =
      float4(inst.borderColor.rgb, inst.borderColor.a * outlineAlpha);
    float4 fillCol = float4(inst.color.rgb, inst.color.a * fillAlpha);
    return lerp(outCol, fillCol, fillAlpha);
  }

  if (fillAlpha <= 0.001) {
    discard;
  }
  return float4(inst.color.rgb, inst.color.a * fillAlpha);
}
