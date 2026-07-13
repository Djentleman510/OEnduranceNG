#include "OStimBridge.h"
#include "SessionManager.h"

#include "Settings.h"



namespace

{

	void OnDataLoaded()

	{

		OENG::Settings::GetSingleton().Refresh();

		SKSE::GetTaskInterface()->AddTask([]() {

			OENG::SessionManager::GetSingleton().OnDataLoaded();

		});

	}



	void OnNewGame()

	{

		OENG::SessionManager::GetSingleton().Shutdown();

		OENG::Settings::GetSingleton().Refresh();

		OnDataLoaded();

	}



	void MessageHandler(SKSE::MessagingInterface::Message* message)

	{

		switch (message->type) {

		case SKSE::MessagingInterface::kDataLoaded:
			OnDataLoaded();
			break;

		case SKSE::MessagingInterface::kNewGame:
			OnNewGame();
			break;

		case SKSE::MessagingInterface::kPostLoadGame:
			OENG::SessionManager::GetSingleton().OnSaveLoaded();
			break;

		default:
			break;
		}

	}

}



DLLEXPORT bool SKSEAPI SKSEPlugin_Load(const SKSE::LoadInterface* a_skse)

{

	DKUtil::Logger::Init(Plugin::NAME, REL::Module::get().version().string());

	SKSE::Init(a_skse);



	INFO("{} v{}.{}.{} loading", Plugin::NAME, Plugin::Version.major(), Plugin::Version.minor(), Plugin::Version.patch());



	const auto messaging = SKSE::GetMessagingInterface();

	if (!messaging->RegisterListener(MessageHandler)) {

		FATAL("Failed to register messaging listener"sv);

		return false;

	}



	INFO("{} loaded", Plugin::NAME);

	return true;

}
