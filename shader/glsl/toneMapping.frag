#version 450

#extension GL_GOOGLE_include_directive : enable

#include "chromatics/ACESUtilities.comp"
#include "chromatics/ACESCommon.comp"
#include "chromatics/chromaticsCommon.comp"

layout(location = 0) in vec2 inTexCoord;
layout(location = 0) out vec4 outColor;

layout(set = 0, binding = 0) uniform sampler2D inSceneColor;
layout(set = 0, binding = 1) uniform sampler3D uColorLUT;

void main()
{
    vec3 hdr = max(texture(inSceneColor, inTexCoord).rgb, vec3(0.0));

    vec3 aces = max(mul(XYZToAP0Mat, mul(sRGBToXYZMat, hdr)), vec3(0.0));

    vec3 mapped = LUTMapping(uColorLUT, aces);

    outColor = vec4(mapped, 1.0);
}
