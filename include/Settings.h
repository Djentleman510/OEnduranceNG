#pragma once

#include <cstdint>

namespace OENG
{
	class Settings
	{
	public:
		static constexpr float EXCITEMENT_PACING_INTERVAL     = 1.0f;
		static constexpr float POST_CLIMAX_SLOWDOWN_INTERVAL  = 1.0f;
		static constexpr float STAMINA_LOW_SPEED_THRESHOLD    = 0.25f;  // 25% stamina → force slow

		struct Values
		{
			float globalMultiplier{ 2.0f };
			bool  excitementPacingEnabled{ true };
			bool  postClimaxSlowdownEnabled{ true };
			bool  debugLogging{ false };
		};

		static Settings& GetSingleton();

		void Refresh();
		[[nodiscard]] const Values& Values() const noexcept { return _values; }

	private:
		Settings() = default;

		struct Values _values{};
	};
}
