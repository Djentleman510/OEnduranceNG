#include "DrainMath.h"

namespace OENG::DrainMath
{
	float Lerp(float a, float b, float t) noexcept
	{
		return a + ((b - a) * t);
	}

	float SmoothStep(float edge0, float edge1, float x) noexcept
	{
		if (edge1 == edge0) {
			return x >= edge1 ? 1.0f : 0.0f;
		}
		float t = (x - edge0) / (edge1 - edge0);
		t = std::clamp(t, 0.0f, 1.0f);
		return t * t * (3.0f - 2.0f * t);
	}
}
