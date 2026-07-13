#include "OStimBridge.h"

#include "Plugin.h"
#include "SessionManager.h"

#include <OStim/InterfaceExchangeMessage.h>
#include <OStim/Threading/ThreadInterface.h>

#include <SKSE/Interfaces.h>

namespace OENG
{
	namespace
	{
		std::string ToLowerTag(std::string_view tag)
		{
			std::string out(tag);
			for (auto& ch : out) {
				if (ch >= 'A' && ch <= 'Z') {
					ch = static_cast<char>(ch - 'A' + 'a');
				}
			}
			return out;
		}
	}

	OStimBridge& OStimBridge::GetSingleton()
	{
		static OStimBridge singleton;
		return singleton;
	}

	bool OStimBridge::AcquirePluginInterface()
	{
		if (_threadInterface) {
			return true;
		}

		const auto messaging = SKSE::GetMessagingInterface();
		if (!messaging) {
			return false;
		}

		OStim::InterfaceExchangeMessage exchange{};
		const auto dispatch = [&](const char* receiver) {
			return messaging->Dispatch(
				OStim::InterfaceExchangeMessage::MESSAGE_TYPE,
				std::addressof(exchange),
				static_cast<std::uint32_t>(sizeof(exchange)),
				receiver);
		};

		if (!dispatch("OStim") && !dispatch(nullptr)) {
			WARN("Failed to dispatch OStim interface exchange message");
			return false;
		}

		if (!exchange.interfaceMap) {
			WARN("OStim did not provide PluginInterface map");
			return false;
		}

		_threadInterface = static_cast<OStim::ThreadInterface*>(
			exchange.interfaceMap->queryInterface(OStim::ThreadInterface::NAME));
		if (!_threadInterface) {
			WARN("OStim Threads interface not available");
			return false;
		}

		INFO("OStim PluginInterface (Threads) acquired");
		return true;
	}

	bool OStimBridge::Initialize()
	{
		if (_api && _callbacksRegistered) {
			return true;
		}

		if (!_api) {
			_api = OstimNG_API::Thread::GetAPI("OEnduranceNG", Plugin::Version);
			if (!_api) {
				WARN("OStim Thread API not available. Is OStim.dll loaded?");
				return false;
			}
		}

		if (!_threadInterface) {
			if (!AcquirePluginInterface()) {
				WARN("OEndurance NG running without OStim PluginInterface; scene tags/performer lookup are degraded");
			}
		}

		RegisterCallbacks();
		INFO("OStim Thread API acquired");
		return true;
	}

	void OStimBridge::Shutdown()
	{
		UnregisterCallbacks();
		_api = nullptr;
		_threadInterface = nullptr;
	}

	void OStimBridge::RegisterCallbacks()
	{
		if (!_api || _callbacksRegistered) {
			return;
		}

		_api->RegisterEventCallback(&OStimBridge::OnThreadEvent, this);
		_callbacksRegistered = true;
	}

	void OStimBridge::UnregisterCallbacks()
	{
		if (!_api || !_callbacksRegistered) {
			return;
		}

		_api->UnregisterEventCallback(&OStimBridge::OnThreadEvent);
		_callbacksRegistered = false;
	}

	void OStimBridge::OnThreadEvent(OstimNG_API::Thread::ThreadEvent event, std::uint32_t threadId, void*)
	{
		auto& sessions = SessionManager::GetSingleton();
		switch (event) {
		case OstimNG_API::Thread::ThreadEvent::ThreadStarted:
			sessions.OnThreadStarted(threadId);
			break;
		case OstimNG_API::Thread::ThreadEvent::ThreadEnded:
			sessions.OnThreadEnded(threadId);
			break;
		case OstimNG_API::Thread::ThreadEvent::NodeChanged:
			sessions.OnNodeChanged(threadId);
			break;
		default:
			break;
		}
	}

	bool OStimBridge::NodeHasAnyTag(std::int32_t threadId, std::string_view tagsCsv) const
	{
		if (!_api || !_threadInterface || tagsCsv.empty()) {
			return false;
		}

		if (_api->IsTransition(static_cast<std::uint32_t>(threadId))) {
			return false;
		}

		auto* thread = _threadInterface->getThread(threadId);
		if (!thread) {
			return false;
		}

		auto* node = thread->getCurrentNode();
		if (!node) {
			return false;
		}

		std::size_t start = 0;
		while (start <= tagsCsv.size()) {
			const auto end = tagsCsv.find(',', start);
			const auto token = tagsCsv.substr(start, end == std::string_view::npos ? std::string_view::npos : end - start);
			if (!token.empty()) {
				const auto tag = ToLowerTag(token);
				if (node->hasTag(tag.c_str())) {
					return true;
				}
			}

			if (end == std::string_view::npos) {
				break;
			}
			start = end + 1;
		}

		return false;
	}

	const char* OStimBridge::GetThreadSceneId(std::int32_t threadId) const noexcept
	{
		if (_threadInterface) {
			auto* thread = _threadInterface->getThread(threadId);
			if (thread) {
				if (auto* node = thread->getCurrentNode()) {
					const char* id = node->getNodeID();
					if (id && id[0] != '\0') {
						return id;
					}
				}
			}
		}

		if (_api) {
			return _api->GetCurrentSceneID(static_cast<std::uint32_t>(threadId));
		}

		return nullptr;
	}

		int OStimBridge::GetActionPerformerIndex(std::int32_t threadId, int actionIndex) const
		{
			if (!_threadInterface || actionIndex < 0) {
				return 0;
			}

			auto* thread = _threadInterface->getThread(threadId);
			if (!thread) {
				return 0;
			}

			auto* node = thread->getCurrentNode();
			if (!node || static_cast<std::uint32_t>(actionIndex) >= node->getActionCount()) {
				return 0;
			}

			auto* action = node->getAction(static_cast<std::uint32_t>(actionIndex));
			if (!action) {
				return 0;
			}

			// Matches OMetadata.GetActionPerformer: returns action.roles.actor
			const auto index = action->getActor(OStim::Role::ACTOR);
			return index >= 0 ? index : 0;
		}

		bool OStimBridge::IsCurrentNodeIdle(std::int32_t threadId) const noexcept
		{
			// Without PluginInterface, fall back to GetMaxSpeed() check.
			if (!_threadInterface) {
				auto* api = API();
				return api ? api->GetMaxSpeed(static_cast<std::uint32_t>(threadId)) <= 0 : true;
			}

			auto* thread = _threadInterface->getThread(threadId);
			if (!thread) return true;

			auto* node = thread->getCurrentNode();
			if (!node) return true;

			// Hub/root nodes (scene selection) have NO actions.
			if (node->getActionCount() == 0) return true;

			// Intro/idle nodes — standing/lying without active stimulation.
			// OStim scenes always start from an intro; it should not drain.
			if (node->hasTag("intro") || node->hasTag("idle")) return true;

			return false;
		}
}
