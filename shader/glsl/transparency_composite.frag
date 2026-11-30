#version 450

layout(input_attachment_index = 0, set = 0, binding = 0) uniform subpassInput inAccum;
layout(input_attachment_index = 1, set = 0, binding = 1) uniform subpassInput inRevealage;

layout(location = 0) out vec4 outColor;

void main()
{
    float revealage = subpassLoad(inRevealage).r;

    if (revealage >= 1.0)
    {
        discard;
    }

    vec4 accum = subpassLoad(inAccum);

    vec3 color = accum.rgb / max(accum.a, 1e-5);
    float alpha = 1.0 - revealage;

    outColor = vec4(color, alpha);
}
