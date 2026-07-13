#pragma once



namespace OENG::DrainMath

{

	[[nodiscard]] float Lerp(float a, float b, float t) noexcept;

	[[nodiscard]] float SmoothStep(float edge0, float edge1, float x) noexcept;



	template <typename HasTagFn>

	[[nodiscard]] float ComputeRoleDrainMultiplier(std::string_view sceneId, bool isDomRole, bool isSubRole, HasTagFn&& hasTag) noexcept

	{

		float multiplier = 1.0f;



		if (hasTag(sceneId, "standing")) {

			multiplier = 1.5f;

		} else if (hasTag(sceneId, "cowgirl,reversedcowgirl,riding,amazon")) {

			multiplier = isSubRole ? 1.5f : 0.5f;

		} else if (hasTag(sceneId, "doggystyle,doggy,frombehind")) {

			multiplier = isDomRole ? 1.05f : 1.15f;

		} else if (hasTag(sceneId, "prone,pronebone")) {

			multiplier = 1.2f;

		} else if (hasTag(sceneId, "missionary,lying,laying,onback,kneeling,bed")) {

			multiplier = 0.8f;

		}



		if (hasTag(sceneId, "handjob,footjob,titjob,boobjob,thighjob")) {

			multiplier *= isDomRole ? 0.7f : 0.6f;

		} else if (hasTag(sceneId, "fingering,masturbation")) {

			multiplier *= 0.6f;

		} else if (hasTag(sceneId, "spanking,spank")) {

			multiplier *= isDomRole ? 0.3f : 3.0f;

		} else if (hasTag(sceneId, "oral,blowjob,cunnilingus,fellatio,licking,kissing")) {

			multiplier *= 0.3f;

		} else if (hasTag(sceneId, "touching,caressing,rubbing")) {

			multiplier *= 0.1f;

		}



		return std::max(multiplier, 0.1f);

	}

}

