#pragma once

#include <cmath>
#include <glm/glm.hpp>

namespace XrayEngine
{
	inline const glm::mat3 AP0ToXYZMat = glm::mat3(
		0.9525523959, 0.0000000000, 0.0000936786,
		0.3439664498, 0.7281660966,-0.0721325464,
		0.0000000000, 0.0000000000, 1.0088251844);

	inline const glm::mat3 XYZToAP0Mat = glm::mat3(
		1.0498110175, 0.0000000000,-0.0000974845,
		-0.4959030231, 1.3733130458, 0.0982400361,
		0.0000000000, 0.0000000000, 0.9912520182);

	inline const glm::mat3 AP1ToXYZMat = glm::mat3(
		0.6624541811, 0.1340042065, 0.1561876870,
		0.2722287168, 0.6740817658, 0.0536895174,
		-0.0055746495, 0.0040607335, 1.0103391003);

	inline const glm::mat3 XYZToAP1Mat = glm::mat3(
		1.6410233797, -0.3248032942, -0.2364246952,
		-0.6636628587,  1.6153315917,  0.0167563477,
		0.0117218943, -0.0082844420,  0.9883948585);

	//mul( AP0ToXYZMat, XYZToAP1Mat );
	inline const glm::mat3 AP0ToAP1Mat = glm::mat3(
		1.4514393161, -0.2365107469, -0.2149285693,
		-0.0765537734,  1.1762296998, -0.0996759264,
		0.0083161484, -0.0060324498,  0.9977163014);

	//mul( AP1ToXYZMat, XYZToAP0Mat );
	inline const glm::mat3 AP1ToAP0Mat = glm::mat3(
		0.6954522414,  0.1406786965,  0.1638690622,
		0.0447945634,  0.8596711185,  0.0955343182,
		-0.0055258826,  0.0040252103,  1.0015006723);

	// REC 709 primaries
	inline const glm::mat3 XYZToSRGBMat = glm::mat3(
		3.2409699419, -1.5373831776, -0.4986107603,
		-0.9692436363,  1.8759675015,  0.0415550574,
		0.0556300797, -0.2039769589,  1.0569715142);

	inline const glm::mat3 sRGBToXYZMat = glm::mat3(
		0.4123907993, 0.3575843394, 0.1804807884,
		0.2126390059, 0.7151686788, 0.0721923154,
		0.0193308187, 0.1191947798, 0.9505321522);

	// REC 2020 primaries
	inline const glm::mat3 XYZToRec2020Mat = glm::mat3(
		1.7166511880, -0.3556707838, -0.2533662814,
		-0.6666843518,  1.6164812366,  0.0157685458,
		0.0176398574, -0.0427706133,  0.9421031212);

	inline const glm::mat3 Rec2020ToXYZMat = glm::mat3(
		0.6369580483, 0.1446169036, 0.1688809752,
		0.2627002120, 0.6779980715, 0.0593017165,
		0.0000000000, 0.0280726930, 1.0609850577);

	// P3, D65 primaries
	inline const glm::mat3 XYZToP3D65Mat = glm::mat3(
		2.4934969119, -0.9313836179, -0.4027107845,
		-0.8294889696,  1.7626640603,  0.0236246858,
		0.0358458302, -0.0761723893,  0.9568845240);

	inline const glm::mat3 P3D65ToXYZMat = glm::mat3(
		0.4865709486, 0.2656676932, 0.1982172852,
		0.2289745641, 0.6917385218, 0.0792869141,
		0.0000000000, 0.0451133819, 1.0439443689);

	// CAT: Chromatic Adaptation Transform
	// Bradford chromatic adaptation transforms between ACES white point (D60) and sRGB white point (D65)
	inline const glm::mat3 D65ToD60CAT = glm::mat3(
		1.0130349146, 0.0061052578, -0.0149709436,
		0.0076982301, 0.9981633521, -0.0050320385,
		-0.0028413174, 0.0046851567,  0.9245061375);

	inline const glm::mat3 D60ToD65CAT = glm::mat3(
		0.9872240087, -0.0061132286, 0.0159532883,
		-0.0075983718,  1.0018614847, 0.0053300358,
		0.0030725771, -0.0050959615, 1.0816806031);

	// CAM16 (Color Appearance Model 2016) 
	inline const glm::mat3 CAM16ToXYZMat = glm::mat3(
		2.0512756811, -1.1400313439,  0.0887556628,
		0.4269389763,  0.7005835277, -0.1275225040,
		-0.0174712779, -0.0384725929,  1.0589468739);

	inline const glm::mat3 XYZToCAM16Mat = glm::mat3(
		0.3640744835,  0.5947008156, 0.04110127349,
		-0.2222450987,  1.0738554823, 0.14794533610,
		-0.0020676190,  0.0488260453, 0.95038755696);

	inline const glm::mat3 panlrcm = glm::mat3(
		460.0,  451.0,    288.0,
		460.0, -891.0,   -261.0,
		460.0, -220.0, -6300.0);

	constexpr float referenceLuminance = 100.0f;

	constexpr float L_A = 100.0f;   // absolute adapting luminance
	constexpr float Y_b = 20.0f;    // relative background luminance

	constexpr float ac_resp = 1.0f;
	constexpr float ra = 2.0f * ac_resp;
	constexpr float ba = 0.05f + (2.0f - ra);

	inline const glm::vec3 surround = glm::vec3(0.9f, 0.59f, 0.9f);

	inline glm::vec3 mul(const glm::mat3 &m, const glm::vec3 &v) { return v * m; }
	inline glm::vec2 mul(const glm::mat2 &m, const glm::vec2 &v) { return v * m; }
	inline float mul(const glm::vec3 &a, const glm::vec3 &b) { return glm::dot(a, b); }

	inline float lerp(float a, float b, float t) { return a + (b - a) * t; }
	inline glm::vec2 lerp(const glm::vec2 &a, const glm::vec2 &b, float t) { return glm::mix(a, b, t); }
	inline glm::vec3 lerp(const glm::vec3 &a, const glm::vec3 &b, float t) { return glm::mix(a, b, t); }

	// Signed power: keeps the sign of the base.
	inline float spow(float x, float y) { return std::copysign(std::pow(std::abs(x), y), x); }
	inline glm::vec3 spow(const glm::vec3 &x, float y)
	{
		return glm::sign(x) * glm::pow(glm::abs(x), glm::vec3(y));
	}

	inline float sdiv(float a, float b) { return b == 0.0f ? 0.0f : a / b; }

	inline float smin(float a, float b, float k)
	{
		const float h = glm::clamp(0.5f + 0.5f * (b - a) / k, 0.0f, 1.0f);
		return lerp(b, a, h) - k * h * (1.0f - h);
	}

	inline float copysign(float mag, float sgn) { return std::copysign(mag, sgn); }
	inline glm::vec3 copysign(float mag, const glm::vec3 &sgn)
	{
		return glm::abs(glm::vec3(mag)) * glm::sign(sgn);
	}

	inline float atan2(float y, float x) { return std::atan2(y, x); }
	inline float degrees_to_radians(float d) { return glm::radians(d); }
	inline float radians_to_degrees(float r) { return glm::degrees(r); }
	inline float log10(float x) { return std::log10(x); }
}