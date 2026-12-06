#pragma once

#include <glm/glm.hpp>

#include "render/compute/chromatics/ACESCommon.hpp"

namespace XrayEngine
{
    class ACESTransform
    {
    public:
        static glm::vec3 JMhToRGB(glm::vec3 JMh, glm::vec3 XYZ_w, const glm::mat3 &XYZToRGBMat);
        static glm::vec3 JMhToXYZ(glm::vec3 JMh, glm::vec3 XYZ_w);
        static glm::vec3 RGBToJMh(glm::vec3 RGB, glm::vec3 XYZ_w, const glm::mat3 &RGBToXYZMat);
        static glm::vec3 XYZToJMh(glm::vec3 XYZ, glm::vec3 XYZ_w);
        static float YToJ(float Y);
        static glm::vec3 PostAdaptationNonLinearResponseCompressionForward(glm::vec3 RGB, float F_L);
        static glm::vec3 PostAdaptationNonLinearResponseCompressionInverse(glm::vec3 RGB, float F_L);
    };
}