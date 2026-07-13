#include "SessionManager.h"

#include "DrainMath.h"
#include "OStimBridge.h"
#include "Settings.h"

#include <SKSE/Interfaces.h>

#include <cstring>

namespace OENG {


std::uint32_t SessionManager::FillActors(std::int32_t threadId,
	OstimNG_API::Thread::ActorData* buffer, std::uint32_t size)
{
	auto* api = OStimBridge::GetSingleton().API();
	return api ? api->GetActors(static_cast<std::uint32_t>(threadId), buffer, size) : 0;
}

RE::Actor* SessionManager::LookupActor(std::uint32_t formId) const
{
	return formId != 0 ? RE::TESForm::LookupByID<RE::Actor>(formId) : nullptr;
}

float SessionManager::GetThreadPeakExcitement(std::int32_t threadId)
{
	OstimNG_API::Thread::ActorData buffer[MAX_ACTORS_PER_SLOT]{};
	const auto count = FillActors(threadId, buffer, MAX_ACTORS_PER_SLOT);
	float highest = 0.0f;
	for (std::uint32_t i = 0; i < count; ++i)
		highest = std::max(highest, buffer[i].excitement);
	return highest;
}

bool SessionManager::HasSceneTag(std::int32_t threadId, std::string_view tags) const
{
	return OStimBridge::GetSingleton().NodeHasAnyTag(threadId, tags);
}


SessionManager& SessionManager::GetSingleton()
{
	static SessionManager instance;
	return instance;
}


void SessionManager::OnDataLoaded()
{
	Settings::GetSingleton().Refresh();

	if (!OStimBridge::GetSingleton().Initialize()) {
		WARN("OEndurance NG loaded without OStim APIs");
		return;
	}

	_running = true;
	_updateThread = std::thread([this]() {
		while (_running) {
			std::this_thread::sleep_for(std::chrono::milliseconds(100));
			SKSE::GetTaskInterface()->AddTask([this]() {
				this->Update(TICK_INTERVAL);
			});
		}
	});

	SyncRunningThreads();
	INFO("OEndurance NG ready (100ms background thread)");
}

void SessionManager::OnSaveLoaded()
{
	if (!OStimBridge::GetSingleton().IsReady()) {
		OnDataLoaded();
		return;
	}
	SyncRunningThreads();
}

void SessionManager::Shutdown()
{
	_running = false;
	if (_updateThread.joinable())
		_updateThread.join();

	for (std::size_t s = 0; s < _slots.size(); ++s)
		if (_slots[s].threadId >= 0)
			CleanupSlot(static_cast<std::int32_t>(s));

	OStimBridge::GetSingleton().Shutdown();
	_syncCooldown = 0;
}


void SessionManager::OnThreadStarted(std::uint32_t threadId)
{
	if (!OStimBridge::GetSingleton().TryEnsureReady()) {
		WARN("Thread {} started but OEndurance NG not initialized", threadId);
		return;
	}
	INFO("OStim thread {} started", threadId);
	SKSE::GetTaskInterface()->AddTask([threadId]() {
		SessionManager::GetSingleton().StartThread(static_cast<std::int32_t>(threadId));
	});
}

void SessionManager::OnThreadEnded(std::uint32_t threadId)
{
	INFO("OStim thread {} ended", threadId);
	SKSE::GetTaskInterface()->AddTask([threadId]() {
		auto& self = GetSingleton();
		const auto slot = self.FindSlotForThread(static_cast<std::int32_t>(threadId));
		if (slot >= 0) self.CleanupSlot(slot);
	});
}

void SessionManager::OnNodeChanged(std::uint32_t threadId)
{
	SKSE::GetTaskInterface()->AddTask([threadId]() {
		auto& self = GetSingleton();
		const auto slot = self.FindSlotForThread(static_cast<std::int32_t>(threadId));
		if (slot < 0) return;

		auto* api = OStimBridge::GetSingleton().API();
		if (!api) return;

		const char* sceneId = OStimBridge::GetSingleton().GetThreadSceneId(
			static_cast<std::int32_t>(threadId));
		if (!sceneId || sceneId[0] == '\0') {
			self.HandleSceneChange(slot, static_cast<std::int32_t>(threadId));
			return;
		}

		auto& state = self._slots[slot];
		if (state.lastSceneId[0] && strcmp(state.lastSceneId, sceneId) == 0) return;

		INFO("Thread {} scene -> '{}' (speed={}, max={})",
			threadId, sceneId,
			api->GetCurrentSpeed(threadId), api->GetMaxSpeed(threadId));

		self.HandleSceneChange(slot, static_cast<std::int32_t>(threadId));
		self.HandleAnimChange(slot, static_cast<std::int32_t>(threadId));
		strncpy(state.lastSceneId, sceneId, MAX_SCENE_ID_LEN - 1);
		state.lastSceneId[MAX_SCENE_ID_LEN - 1] = '\0';
	});
}


std::int32_t SessionManager::FindSlotForThread(std::int32_t threadId) const noexcept
{
	const auto n = static_cast<std::int32_t>(_slots.size());
	for (std::int32_t s = 0; s < n; ++s)
		if (_slots[s].threadId == threadId) return s;
	return -1;
}

std::int32_t SessionManager::AllocSlotForThread(std::int32_t threadId)
{
	const auto existing = FindSlotForThread(threadId);
	if (existing >= 0) return existing;
	const auto n = static_cast<std::int32_t>(_slots.size());
	for (std::int32_t s = 0; s < n; ++s)
		if (_slots[s].threadId < 0) return s;
	_slots.emplace_back();
	return static_cast<std::int32_t>(_slots.size()) - 1;
}

void SessionManager::CleanupSlot(std::int32_t slot)
{
	if (slot >= 0 && static_cast<std::size_t>(slot) < _slots.size())
		_slots[slot] = SlotState{};
}

void SessionManager::SyncRunningThreads()
{
	if (!OStimBridge::GetSingleton().TryEnsureReady()) return;
	auto* api = OStimBridge::GetSingleton().API();
	if (!api) return;

	if (api->IsThreadValid(0) && FindSlotForThread(0) < 0) StartThread(0);
	for (std::int32_t tid = 1; tid < 128; ++tid)
		if (api->IsThreadValid(static_cast<std::uint32_t>(tid)) && FindSlotForThread(tid) < 0)
			StartThread(tid);
}

void SessionManager::StartThread(std::int32_t threadId)
{
	auto* api = OStimBridge::GetSingleton().API();
	if (!api || !api->IsThreadValid(static_cast<std::uint32_t>(threadId))) {
		WARN("StartThread: thread {} invalid", threadId);
		return;
	}

	const auto slot = AllocSlotForThread(threadId);

	auto& state = _slots[slot];
	state = SlotState{};
	state.threadId = threadId;
	state.isIdle = true;
	state.lastSpeed = -1;

	const char* sceneId = OStimBridge::GetSingleton().GetThreadSceneId(threadId);
	if (sceneId && sceneId[0] != '\0') {
		INFO("Thread {} in slot {} scene='{}'", threadId, slot, sceneId);
		HandleSceneChange(slot, threadId);
		HandleAnimChange(slot, threadId);
		strncpy(state.lastSceneId, sceneId, MAX_SCENE_ID_LEN - 1);
		state.lastSceneId[MAX_SCENE_ID_LEN - 1] = '\0';
	} else {
		INFO("Thread {} in slot {} (waiting)", threadId, slot);
		HandleSceneChange(slot, threadId);
	}
}


void SessionManager::HandleSceneChange(std::int32_t slot, std::int32_t threadId)
{
	auto& state = _slots[slot];
	auto* api = OStimBridge::GetSingleton().API();
	if (!api) return;

	if (OStimBridge::GetSingleton().IsCurrentNodeIdle(threadId)) {
		state.isIdle = true;
		state.midSpeed = 0;
		state.lastSceneId[0] = '\0';
		for (auto& m : state.drainMult) m = 0.0f;
		return;
	}

	state.isIdle = false;
	const char* sceneId = OStimBridge::GetSingleton().GetThreadSceneId(threadId);
	if (sceneId && sceneId[0] != '\0') {
		strncpy(state.lastSceneId, sceneId, MAX_SCENE_ID_LEN - 1);
		state.lastSceneId[MAX_SCENE_ID_LEN - 1] = '\0';
	}

	const auto maxSpeed = api->GetMaxSpeed(static_cast<std::uint32_t>(threadId));
	state.midSpeed = (maxSpeed > 0) ? (maxSpeed / 2) : 0;
}

void SessionManager::HandleAnimChange(std::int32_t slot, std::int32_t threadId)
{
	auto& state = _slots[slot];
	auto* api = OStimBridge::GetSingleton().API();
	if (!api || state.isIdle) return;

	OstimNG_API::Thread::ActorData buffer[MAX_ACTORS_PER_SLOT]{};
	const auto count = std::min(
		FillActors(threadId, buffer, MAX_ACTORS_PER_SLOT),
		static_cast<std::uint32_t>(MAX_ACTORS_PER_SLOT));

	RE::Actor* dom = (count > 0) ? LookupActor(buffer[0].formID) : nullptr;
	RE::Actor* sub = (count > 1) ? LookupActor(buffer[1].formID) : nullptr;

	auto tagFn = [this, threadId](std::string_view, std::string_view tags) {
		return HasSceneTag(threadId, tags);
	};

	for (std::int32_t i = MAX_ACTORS_PER_SLOT - 1; i >= static_cast<std::int32_t>(count); --i)
		state.drainMult[i] = 0.0f;

	for (std::uint32_t i = 0; i < count; ++i) {
		auto* actor = LookupActor(buffer[i].formID);
		bool isDom = actor && (actor == dom);
		bool isSub = actor && (actor == sub);
		state.drainMult[i] =
			DrainMath::ComputeRoleDrainMultiplier(state.lastSceneId, isDom, isSub, tagFn);
	}
}

void SessionManager::Update(float dt)
{
	auto* api = OStimBridge::GetSingleton().API();
	if (!api) return;

	for (std::int32_t s = 0; static_cast<std::size_t>(s) < _slots.size(); ++s) {
		const auto tid = _slots[s].threadId;
		if (tid < 0) continue;
		if (!api->IsThreadValid(static_cast<std::uint32_t>(tid))) {
			CleanupSlot(s);
			continue;
		}
		ProcessThreadUpdate(s, tid, dt);
	}

	if (_syncCooldown > 0) --_syncCooldown;
	else { SyncRunningThreads(); _syncCooldown = 4; }
}

void SessionManager::ProcessThreadUpdate(std::int32_t slot, std::int32_t threadId, float dt)
{
	const auto& settings = Settings::GetSingleton().Values();
	auto* api = OStimBridge::GetSingleton().API();
	if (!api) return;

	auto& state = _slots[slot];
	HandleSceneChange(slot, threadId);

	const auto speed = api->GetCurrentSpeed(static_cast<std::uint32_t>(threadId));
	if (speed < 0) return;

	if (state.isIdle) {
		for (auto& m : state.drainMult) m = 0.0f;
		state.lastSpeed = speed;
		return;
	}

	bool needsRefresh = true;
	for (const auto m : state.drainMult)
		if (m > 0.0f) { needsRefresh = false; break; }
	if (needsRefresh || state.lastSpeed < 0)
		HandleAnimChange(slot, threadId);

	// Fetch actor data once — shared by pacing, climax, drain, stamina.
	OstimNG_API::Thread::ActorData actors[MAX_ACTORS_PER_SLOT]{};
	const auto actorCount = FillActors(threadId, actors, MAX_ACTORS_PER_SLOT);

	bool pacingActive = false, climaxActive = false;
	if (settings.postClimaxSlowdownEnabled)
		climaxActive = UpdatePostClimaxSlowdown(slot, threadId, dt, actors, actorCount);
	if (settings.excitementPacingEnabled)
		pacingActive = UpdateExcitementPacing(slot, threadId, dt, actors, actorCount);

	// drain 1/sec
	state.drainAccumulator += dt;
	if (state.drainAccumulator >= 1.0f) {
		state.drainAccumulator -= 1.0f;
		ApplyStaminaDrain(slot, actors, actorCount);
	}

	// low stam → mid speed
	if (!pacingActive && !climaxActive && speed > state.midSpeed) {
		for (std::uint32_t i = 0; i < actorCount; ++i) {
			auto* a = LookupActor(actors[i].formID);
			if (!a) continue;
			auto* av = a->AsActorValueOwner();
			float cur = av->GetActorValue(RE::ActorValue::kStamina);
			float max = av->GetPermanentActorValue(RE::ActorValue::kStamina);
			if (max > 0.001f && cur / max < Settings::STAMINA_LOW_SPEED_THRESHOLD) {
				api->SetSpeed(static_cast<std::uint32_t>(threadId), state.midSpeed);
				break;
			}
		}
	}

	state.lastSpeed = speed;
}


void SessionManager::ApplyStaminaDrain(std::int32_t slot,
	const OstimNG_API::Thread::ActorData* buffer, std::uint32_t count)
{
	const auto& settings = Settings::GetSingleton().Values();
	if (settings.globalMultiplier <= 0.0f) return;

	auto& state = _slots[slot];
	const auto n = std::min(count, static_cast<std::uint32_t>(MAX_ACTORS_PER_SLOT));
	for (std::uint32_t i = 0; i < n; ++i) {
		if (state.drainMult[i] <= 0.0f) continue;
		auto* actor = LookupActor(buffer[i].formID);
		if (!actor) continue;

		auto* av = actor->AsActorValueOwner();
		const float curStam = av->GetActorValue(RE::ActorValue::kStamina);
		if (curStam <= 0.001f) continue;
		float dmg = curStam * (settings.globalMultiplier / 100.0f) * state.drainMult[i];

		if (dmg > 0.0f) {
			av->RestoreActorValue(RE::ACTOR_VALUE_MODIFIER::kDamage,
				RE::ActorValue::kStamina, -dmg);
		}
	}
}


static constexpr float JUMP_THRESHOLD = 1.0f;

std::int32_t SessionManager::ComputeExcitementTargetSpeed(
	const SlotState& slot, std::int32_t maxSpeed, float intensity) const
{
	if (maxSpeed <= 0) return 0;
	if (maxSpeed <= slot.midSpeed) return maxSpeed;
	auto range = maxSpeed - slot.midSpeed;
	auto t = slot.midSpeed + static_cast<std::int32_t>(static_cast<float>(range) * intensity + 0.5f);
	return std::clamp(t, slot.midSpeed, maxSpeed);
}

bool SessionManager::UpdateExcitementPacing(std::int32_t slot, std::int32_t threadId, float dt,
	const OstimNG_API::Thread::ActorData* actors, std::uint32_t actorCount)
{
	auto& state = _slots[slot];
	auto* api = OStimBridge::GetSingleton().API();
	if (!api || state.isIdle || state.postClimaxActive) return false;

	float peak = 0.0f;
	for (std::uint32_t i = 0; i < actorCount; ++i)
		peak = std::max(peak, actors[i].excitement);

	float delta = peak - state.lastPacingExcitement;
	if (delta < 0.0f) delta = -delta;
	state.lastPacingExcitement = peak;

	float intensity = std::clamp(peak / 100.0f, 0.0f, 1.0f);
	auto maxSpd = api->GetMaxSpeed(static_cast<std::uint32_t>(threadId));
	auto target = ComputeExcitementTargetSpeed(state, maxSpd, intensity);
	auto curSpd = api->GetCurrentSpeed(static_cast<std::uint32_t>(threadId));
	if (curSpd < 0) curSpd = 0;
	auto spdDelta = target - curSpd;
	if (spdDelta < 0) spdDelta = -spdDelta;

	bool rapid = delta >= JUMP_THRESHOLD || spdDelta >= 2;
	if (state.excitementPacingCooldown > 0.0f && !rapid) {
		state.excitementPacingCooldown -= dt;
		if (state.excitementPacingCooldown < 0.0f) state.excitementPacingCooldown = 0.0f;
		return true;
	}
	if (curSpd == target) {
		state.excitementPacingCooldown = Settings::EXCITEMENT_PACING_INTERVAL;
		return true;
	}

	std::int32_t steps = rapid ? 2 : 1;
	if (rapid && (delta >= 5.0f || spdDelta >= 3)) steps = 3;
	while (steps > 0 && curSpd != target) {
		curSpd += (curSpd < target) ? 1 : -1;
		api->SetSpeed(static_cast<std::uint32_t>(threadId), curSpd);
		--steps;
	}
	state.excitementPacingCooldown = rapid ? Settings::EXCITEMENT_PACING_INTERVAL * 0.5f
	                                       : Settings::EXCITEMENT_PACING_INTERVAL;
	return true;
}

bool SessionManager::UpdatePostClimaxSlowdown(std::int32_t slot, std::int32_t threadId, float dt,
	const OstimNG_API::Thread::ActorData* actors, std::uint32_t actorCount)
{
	auto& state = _slots[slot];
	auto* api = OStimBridge::GetSingleton().API();
	if (!api || state.isIdle) { state.postClimaxActive = false; return false; }

	// climax check
	for (std::uint32_t i = 0; i < actorCount; ++i) {
		if (actors[i].timesClimaxed > state.lastClimaxCount[i]) {
			state.lastClimaxCount[i] = actors[i].timesClimaxed;
			state.postClimaxActive = true;
			state.postClimaxCooldown = 0.0f;
		}
	}

	if (!state.postClimaxActive) return false;

	auto spd = api->GetCurrentSpeed(static_cast<std::uint32_t>(threadId));
	if (spd < 0) spd = 0;
	if (spd <= state.midSpeed) {
		state.postClimaxActive = false;
		return false;
	}
	if (state.postClimaxCooldown > 0.0f) {
		state.postClimaxCooldown -= dt;
		if (state.postClimaxCooldown < 0.0f) state.postClimaxCooldown = 0.0f;
		return true;
	}
	api->SetSpeed(static_cast<std::uint32_t>(threadId), spd - 1);
	state.postClimaxCooldown = Settings::POST_CLIMAX_SLOWDOWN_INTERVAL;
	auto newSpd = api->GetCurrentSpeed(static_cast<std::uint32_t>(threadId));
	if (newSpd <= state.midSpeed) {
		state.postClimaxActive = false;
	}
	return true;
}

} // namespace OENG
