#version 450

layout(location = 0) in vec2 inTexCoord;
layout(location = 0) out vec4 outColor;

layout(set = 0, binding = 0) uniform sampler2D inColor;

// Tuning constants. The original URP shader exposes these through _FxAA_Params;
// we keep them fixed so the pass only needs the single inColor binding.
const float FXAA_ABSOLUTE_LUMA_THRESHOLD = 0.0312;
const float FXAA_RELATIVE_LUMA_THRESHOLD = 0.063;
const float FXAA_SUBPIXEL_BLENDING = 0.75;

// High quality edge search: 10 extra steps with growing step sizes.
const int EXTRA_EDGE_STEPS = 10;
float edgeStepSizes[EXTRA_EDGE_STEPS] = float[EXTRA_EDGE_STEPS](1.0, 1.0, 1.0, 1.0, 1.5, 2.0, 2.0, 2.0, 2.0, 4.0);
const float LAST_EDGE_STEP_GUESS = 8.0;

float Luma(vec3 color)
{
    return dot(color, vec3(0.299, 0.587, 0.114));
}

float SampleLuma(vec2 uv)
{
    return Luma(texture(inColor, uv).rgb);
}

struct LumaNeighborhood
{
    float m, n, e, s, w, ne, se, sw, nw;
    float highest, lowest, range;
};

LumaNeighborhood GetLumaNeighborhood(vec2 uv)
{
    vec2 texel = 1.0 / vec2(textureSize(inColor, 0));

    LumaNeighborhood luma;
    luma.m = SampleLuma(uv);
    luma.n = SampleLuma(uv + vec2(0.0, texel.y));
    luma.e = SampleLuma(uv + vec2(texel.x, 0.0));
    luma.s = SampleLuma(uv + vec2(0.0, -texel.y));
    luma.w = SampleLuma(uv + vec2(-texel.x, 0.0));
    luma.ne = SampleLuma(uv + vec2(texel.x, texel.y));
    luma.se = SampleLuma(uv + vec2(texel.x, -texel.y));
    luma.sw = SampleLuma(uv + vec2(-texel.x, -texel.y));
    luma.nw = SampleLuma(uv + vec2(-texel.x, texel.y));

    luma.highest = max(max(max(max(luma.m, luma.n), luma.e), luma.s), luma.w);
    luma.lowest = min(min(min(min(luma.m, luma.n), luma.e), luma.s), luma.w);
    luma.range = luma.highest - luma.lowest;
    return luma;
}

bool IsHorizontalEdge(LumaNeighborhood luma)
{
    float horizontal =
        2.0 * abs(luma.n + luma.s - 2.0 * luma.m) +
        abs(luma.ne + luma.se - 2.0 * luma.e) +
        abs(luma.nw + luma.sw - 2.0 * luma.w);
    float vertical =
        2.0 * abs(luma.e + luma.w - 2.0 * luma.m) +
        abs(luma.ne + luma.nw - 2.0 * luma.n) +
        abs(luma.se + luma.sw - 2.0 * luma.s);
    return horizontal >= vertical;
}

struct FXAAEdge
{
    bool isHorizontal;
    float pixelStep;
    float lumaGradient;
    float otherLuma;
};

FXAAEdge GetEdge(LumaNeighborhood luma)
{
    vec2 texel = 1.0 / vec2(textureSize(inColor, 0));

    FXAAEdge edge;
    edge.isHorizontal = IsHorizontalEdge(luma);

    float lumaP, lumaN;
    if (edge.isHorizontal)
    {
        edge.pixelStep = texel.y;
        lumaP = luma.n;
        lumaN = luma.s;
    }
    else
    {
        edge.pixelStep = texel.x;
        lumaP = luma.e;
        lumaN = luma.w;
    }

    float gradientP = abs(lumaP - luma.m);
    float gradientN = abs(lumaN - luma.m);

    if (gradientP < gradientN)
    {
        edge.pixelStep = -edge.pixelStep;
        edge.lumaGradient = gradientN;
        edge.otherLuma = lumaN;
    }
    else
    {
        edge.lumaGradient = gradientP;
        edge.otherLuma = lumaP;
    }

    return edge;
}

bool CanSkipFXAA(LumaNeighborhood luma)
{
    return luma.range < max(FXAA_ABSOLUTE_LUMA_THRESHOLD, FXAA_RELATIVE_LUMA_THRESHOLD * luma.highest);
}

float GetSubpixelBlendFactor(LumaNeighborhood luma)
{
    float filterAmount = 2.0 * (luma.n + luma.e + luma.s + luma.w);
    filterAmount += luma.ne + luma.nw + luma.se + luma.sw;
    filterAmount *= 1.0 / 12.0;
    filterAmount = abs(filterAmount - luma.m);
    filterAmount = clamp(filterAmount / luma.range, 0.0, 1.0);
    filterAmount = smoothstep(0.0, 1.0, filterAmount);
    return filterAmount * filterAmount * FXAA_SUBPIXEL_BLENDING;
}

float GetEdgeBlendFactor(LumaNeighborhood luma, FXAAEdge edge, vec2 uv)
{
    vec2 texel = 1.0 / vec2(textureSize(inColor, 0));

    vec2 edgeUV = uv;
    vec2 uvStep = vec2(0.0);
    if (edge.isHorizontal)
    {
        edgeUV.y += 0.5 * edge.pixelStep;
        uvStep.x = texel.x;
    }
    else
    {
        edgeUV.x += 0.5 * edge.pixelStep;
        uvStep.y = texel.y;
    }

    float edgeLuma = 0.5 * (luma.m + edge.otherLuma);
    float gradientThreshold = 0.25 * edge.lumaGradient;

    // Walk towards the positive end of the edge.
    vec2 uvP = edgeUV + uvStep;
    float lumaDeltaP = SampleLuma(uvP) - edgeLuma;
    bool atEndP = abs(lumaDeltaP) >= gradientThreshold;
    for (int i = 0; i < EXTRA_EDGE_STEPS && !atEndP; i++)
    {
        uvP += uvStep * edgeStepSizes[i];
        lumaDeltaP = SampleLuma(uvP) - edgeLuma;
        atEndP = abs(lumaDeltaP) >= gradientThreshold;
    }
    if (!atEndP)
    {
        uvP += uvStep * LAST_EDGE_STEP_GUESS;
    }

    // Walk towards the negative end of the edge.
    vec2 uvN = edgeUV - uvStep;
    float lumaDeltaN = SampleLuma(uvN) - edgeLuma;
    bool atEndN = abs(lumaDeltaN) >= gradientThreshold;
    for (int i = 0; i < EXTRA_EDGE_STEPS && !atEndN; i++)
    {
        uvN -= uvStep * edgeStepSizes[i];
        lumaDeltaN = SampleLuma(uvN) - edgeLuma;
        atEndN = abs(lumaDeltaN) >= gradientThreshold;
    }
    if (!atEndN)
    {
        uvN -= uvStep * LAST_EDGE_STEP_GUESS;
    }

    float distanceToEndP, distanceToEndN;
    if (edge.isHorizontal)
    {
        distanceToEndP = uvP.x - uv.x;
        distanceToEndN = uv.x - uvN.x;
    }
    else
    {
        distanceToEndP = uvP.y - uv.y;
        distanceToEndN = uv.y - uvN.y;
    }

    float distanceToNearestEnd;
    bool deltaSign;
    if (distanceToEndP <= distanceToEndN)
    {
        distanceToNearestEnd = distanceToEndP;
        deltaSign = lumaDeltaP >= 0.0;
    }
    else
    {
        distanceToNearestEnd = distanceToEndN;
        deltaSign = lumaDeltaN >= 0.0;
    }

    if (deltaSign == (luma.m - edgeLuma >= 0.0))
    {
        return 0.0;
    }
    else
    {
        return 0.5 - distanceToNearestEnd / (distanceToEndP + distanceToEndN);
    }
}

void main()
{
    LumaNeighborhood luma = GetLumaNeighborhood(inTexCoord);

    if (CanSkipFXAA(luma))
    {
        outColor = vec4(texture(inColor, inTexCoord).rgb, 1.0);
        return;
    }

    FXAAEdge edge = GetEdge(luma);
    float blendFactor = max(GetSubpixelBlendFactor(luma), GetEdgeBlendFactor(luma, edge, inTexCoord));

    vec2 blendUV = inTexCoord;
    if (edge.isHorizontal)
    {
        blendUV.y += blendFactor * edge.pixelStep;
    }
    else
    {
        blendUV.x += blendFactor * edge.pixelStep;
    }

    outColor = vec4(texture(inColor, blendUV).rgb, 1.0);
}
