#pragma once

#include "OstimNG-API-Thread.h"

#include <atomic>
#include <cstdint>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

namespace OENG {

class SessionManager {
public:
	static constexpr std::int32_t MAX_ACTORS_PER_SLOT = 4;
	static constexpr float        TICK_INTERVAL       = 0.1f;
	static constexpr std::size_t  MAX_SCENE_ID_LEN    = 128;

	static SessionManager& GetSingleton();

	void OnDataLoaded();
	void OnSaveLoaded();
	void Shutdown();

	void OnThreadStarted(std::uint32_t threadId);
	void OnThreadEnded(std::uint32_t threadId);
	void OnNodeChanged(std::uint32_t threadId);

private:
	SessionManager() = default;

	struct SlotState {
		std::int32_t threadId{ -1 };
		bool         isIdle{ true };
		std::int32_t midSpeed{ 0 };
		std::int32_t lastSpeed{ -1 };
		char         lastSceneId[MAX_SCENE_ID_LEN]{};

		std::array<float, MAX_ACTORS_PER_SLOT> drainMult{};

		float excitementPacingCooldown{ 0.0f };
		float lastPacingExcitement{ 0.0f };

		float postClimaxCooldown{ 0.0f };
		bool  postClimaxActive{ false };
		// Previous timesClimaxed per actor, to detect new climaxes.
		std::array<std::int32_t, MAX_ACTORS_PER_SLOT> lastClimaxCount{};

		float drainAccumulator{ 0.0f };
	};

	std::int32_t FindSlotForThread(std::int32_t threadId) const noexcept;
	std::int32_t AllocSlotForThread(std::int32_t threadId);
	void         CleanupSlot(std::int32_t slot);

	void StartThread(std::int32_t threadId);
	void SyncRunningThreads();

	void HandleSceneChange(std::int32_t slot, std::int32_t threadId);
	void HandleAnimChange(std::int32_t slot, std::int32_t threadId);

	void Update(float dt);
	void ProcessThreadUpdate(std::int32_t slot, std::int32_t threadId, float dt);

	void ApplyStaminaDrain(std::int32_t slot,
		const OstimNG_API::Thread::ActorData* buffer, std::uint32_t count);

	bool UpdateExcitementPacing(std::int32_t slot, std::int32_t threadId, float dt,
		const OstimNG_API::Thread::ActorData* buffer, std::uint32_t count);
	bool UpdatePostClimaxSlowdown(std::int32_t slot, std::int32_t threadId, float dt,
		const OstimNG_API::Thread::ActorData* buffer, std::uint32_t count);
	std::int32_t ComputeExcitementTargetSpeed(const SlotState& slot, std::int32_t maxSpeed, float intensity) const;

	std::uint32_t FillActors(std::int32_t threadId, OstimNG_API::Thread::ActorData* buffer, std::uint32_t size);
	RE::Actor*    LookupActor(std::uint32_t formId) const;
	float         GetThreadPeakExcitement(std::int32_t threadId);
	bool          HasSceneTag(std::int32_t threadId, std::string_view tags) const;

	std::vector<SlotState> _slots;

	std::atomic<bool> _running{ false };
	std::thread       _updateThread;
	std::int32_t      _syncCooldown{ 0 };
};

} // namespace OENG
