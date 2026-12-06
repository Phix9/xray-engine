#include "render/compute/chromatics/ACESTransform.hpp"

namespace XrayEngine
{
    glm::vec3 ACESTransform::JMhToRGB(glm::vec3 JMh, glm::vec3 XYZ_w, const glm::mat3 &XYZToRGBMat)
    {
        const glm::vec3 XYZ = JMhToXYZ(JMh, XYZ_w) * (1.0f / referenceLuminance);

        return mul(XYZToRGBMat, XYZ);
    }

    glm::vec3 ACESTransform::JMhToXYZ(glm::vec3 JMh, glm::vec3 XYZ_w)
    {
        float J = JMh[0];
        float M = JMh[1];
        float h = JMh[2];

        float Y_w = XYZ_w[1];

        // Step 0 - Converting CIE XYZ tristimulus values to sharpened RGB values.
        glm::vec3 RGB_w = mul(XYZToCAM16Mat, XYZ_w);

        // Ignore degree of adaptation.
        float D = 1.0;

        // Viewing condition dependent parameters
        float k = 1.0f / (5.0f * L_A + 1.0f);
        float k4 = pow(k, 4.0f);
        float F_L = 0.2f * k4 * (5.0f * L_A) + 0.1f * pow((1.0f - k4), 2.0f) * spow(5.0f * L_A, 1.0f / 3.0f);
        float n = sdiv(Y_b, Y_w);
        float z = 1.48f + sqrt(n);

        glm::vec3 D_RGB = D * Y_w / RGB_w + 1.0f - D;

        glm::vec3 RGB_wc = D_RGB * RGB_w;

        glm::vec3 RGB_aw = PostAdaptationNonLinearResponseCompressionForward(RGB_wc, F_L);

        float A_w = ra * RGB_aw[0] + RGB_aw[1] + ba * RGB_aw[2];

        float hr = degrees_to_radians(h);

        // No Helmholtz-Kohlrausch effect

        // Computing achromatic respons A for the stimulus
        float A = A_w * spow(J / 100.0f, 1.0f / (surround[1] * z));

        // Computing P_p_1 to P_p_2
        float P_p_1 = 43.0f * surround[2];
        float P_p_2 = A;

        // Step 3 - Computing opponent colour dimensions a and b
        float gamma = M / P_p_1;
        float a = gamma * cos(hr);
        float b = gamma * sin(hr);

        // Step 4 - Applying post-adaptation non-linear response compression matrix
        glm::vec3 camVec = glm::vec3(P_p_2, a, b);
        glm::vec3 RGB_a = (1.0f / 1403.0f) * mul(panlrcm, camVec);

        // Step 5 - Applying the inverse post-adaptation non-linear respnose compression
        glm::vec3 RGB_c = PostAdaptationNonLinearResponseCompressionInverse(RGB_a, F_L);

        // Step 6
        glm::vec3 RGB = RGB_c / D_RGB;

        // Step 7
        glm::vec3 XYZ = mul(CAM16ToXYZMat, RGB);

        return XYZ;
    }

    glm::vec3 ACESTransform::RGBToJMh(glm::vec3 RGB, glm::vec3 XYZ_w, const glm::mat3 &RGBToXYZMat)
    {
        const glm::vec3 XYZ = mul(RGBToXYZMat, RGB) * referenceLuminance;

        return XYZToJMh(XYZ, XYZ_w);
    }

    glm::vec3 ACESTransform::XYZToJMh(glm::vec3 XYZ, glm::vec3 XYZ_w)
    {
        const float Y_w = XYZ_w[1];

        const glm::vec3 RGB_w = mul(XYZToCAM16Mat, XYZ_w);

        const float D = 1.0f;

        const float k = 1.0f / (5.0f * L_A + 1.0f);
        const float k4 = k * k * k * k;
        const float F_L = 0.2f * k4 * (5.0f * L_A) + 0.1f * std::pow(1.0f - k4, 2.0f) * std::pow(5.0f * L_A, 1.0f / 3.0f);
        const float n = Y_b / Y_w;
        const float z = 1.48f + std::sqrt(n);

        const glm::vec3 D_RGB = D * Y_w / RGB_w + 1.0f - D;

        const glm::vec3 RGB_wc = D_RGB * RGB_w;
        const glm::vec3 RGB_aw = PostAdaptationNonLinearResponseCompressionForward(RGB_wc, F_L);
        const float A_w = ra * RGB_aw[0] + RGB_aw[1] + ba * RGB_aw[2];

        // steps 1..3
        const glm::vec3 RGB = mul(XYZToCAM16Mat, XYZ);
        const glm::vec3 RGB_c = D_RGB * RGB;
        const glm::vec3 RGB_a = PostAdaptationNonLinearResponseCompressionForward(RGB_c, F_L);

        // Step 4 - opponent colour dimensions
        const float a = RGB_a[0] - 12.0f * RGB_a[1] / 11.0f + RGB_a[2] / 11.0f;
        const float b = (RGB_a[0] + RGB_a[1] - 2.0f * RGB_a[2]) / 9.0f;

        const float hr = std::atan2(b, a);
        const float h = glm::mod(radians_to_degrees(hr), 360.0f);

        // Steps 6..9 - lightness and colourfulness
        const float A = ra * RGB_a[0] + RGB_a[1] + ba * RGB_a[2];
        const float J = 100.0f * std::pow(A / A_w, surround[1] * z);
        const float M = (J == 0.0f) ? 0.0f : 43.0f * surround[2] * std::sqrt(a * a + b * b);

        return glm::vec3(J, M, h);
    }

    float ACESTransform::YToJ(float Y)
    {
        // Viewing condition dependent parameters (could be pre-calculated)
        const float k = 1.0f / (5.0f * L_A + 1.0f);
        const float k4 = k * k * k * k;
        const float F_L = 0.2f * k4 * (5.0f * L_A) + 0.1f * std::pow((1.0f - k4), 2.0f) * std::pow(5.0f * L_A, 1.0f / 3.0f);
        const float n = Y_b / 100.0f;
        const float z = 1.48f + std::sqrt(n);
        const float F_L_W = std::pow(F_L, 0.42f);
        const float A_w = (400.0f * F_L_W) / (27.13f + F_L_W);

        const float F_L_Y = std::pow(F_L * std::fabs(Y) / 100.0f, 0.42f);

        const float J = 100.0f * std::pow(((400.0f * F_L_Y) / (27.13f + F_L_Y)) / A_w, surround[1] * z);

        return std::copysign(J, Y);
    }

    glm::vec3 ACESTransform::PostAdaptationNonLinearResponseCompressionForward(glm::vec3 RGB, float F_L)
    {
        glm::vec3 F_L_RGB = spow(F_L * abs(RGB) / 100.0f, 0.42f);
        glm::vec3 RGB_c = (400.0f * copysign(1.0f, RGB) * F_L_RGB) / (27.13f + F_L_RGB);

        return RGB_c;
    }

    glm::vec3 ACESTransform::PostAdaptationNonLinearResponseCompressionInverse(glm::vec3 RGB, float F_L)
    {
        glm::vec3 RGB_p = sign(RGB) * 100.0f / F_L * spow((27.13f * abs(RGB)) / (400.0f - abs(RGB)), 1.0f / 0.42f);

        return RGB_p;
    }
}