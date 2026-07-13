#pragma once

#include "OstimNG-API-Thread.h"

namespace OStim
{
	class ThreadInterface;
}

namespace OENG
{
	class OStimBridge
	{
	public:
		static OStimBridge& GetSingleton();

		bool Initialize();
		void Shutdown();

		[[nodiscard]] bool IsReady() const noexcept { return _api != nullptr; }
		[[nodiscard]] bool HasPluginInterface() const noexcept { return _threadInterface != nullptr; }
		[[nodiscard]] bool TryEnsureReady() { return Initialize(); }
		[[nodiscard]] OstimNG_API::Thread::IThreadInterface* API() const noexcept { return _api; }

		[[nodiscard]] bool        NodeHasAnyTag(std::int32_t threadId, std::string_view tagsCsv) const;
		[[nodiscard]] int         GetActionPerformerIndex(std::int32_t threadId, int actionIndex) const;
		[[nodiscard]] const char* GetThreadSceneId(std::int32_t threadId) const noexcept;
		// Returns true if the current node has no actions (hub/scene-selection idle).
		[[nodiscard]] bool        IsCurrentNodeIdle(std::int32_t threadId) const noexcept;

	private:
		OStimBridge() = default;

		bool AcquirePluginInterface();

		void RegisterCallbacks();
		void UnregisterCallbacks();

		static void OnThreadEvent(OstimNG_API::Thread::ThreadEvent event, std::uint32_t threadId, void* userData);

		OstimNG_API::Thread::IThreadInterface* _api{ nullptr };
		OStim::ThreadInterface*                _threadInterface{ nullptr };
		bool                                   _callbacksRegistered{ false };
	};
}
