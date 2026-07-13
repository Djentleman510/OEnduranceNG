#include "Settings.h"

#include <SimpleIni.h>

namespace OENG
{
	namespace
	{
		std::filesystem::path GetIniPath()
		{
			HMODULE module = nullptr;
			if (!::GetModuleHandleExW(
					GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
					reinterpret_cast<LPCWSTR>(&GetIniPath),
					&module)) {
				return std::filesystem::path("Data/SKSE/Plugins/OEnduranceNG.ini");
			}

			wchar_t modulePath[MAX_PATH]{};
			::GetModuleFileNameW(module, modulePath, MAX_PATH);
			auto path = std::filesystem::path(modulePath);
			path.replace_filename(L"OEnduranceNG.ini");
			return path;
		}

		void WriteDefaults(const std::filesystem::path& path)
		{
			std::error_code ec;
			std::filesystem::create_directories(path.parent_path(), ec);

			std::ofstream out(path);
			if (!out) return;

			out << "; OEndurance NG\n";
			out << "; Drain is % of CURRENT stamina per second (exponential decay).\n";
			out << "; GlobalMultiplier: 2.0 = 2% x drainMult per second.\n\n";

			out << "[Drain]\n";
			out << "GlobalMultiplier=2.0\n\n";

			out << "[Excitement]\n";
			out << "ExcitementPacingEnabled=1\n";
			out << "PostClimaxSlowdownEnabled=1\n\n";

			out << "[Debug]\n";
			out << "Logging=0\n";
		}
	}

	Settings& Settings::GetSingleton()
	{
		static Settings singleton;
		return singleton;
	}

	void Settings::Refresh()
	{
		const auto path = GetIniPath();
		if (!std::filesystem::exists(path)) {
			WriteDefaults(path);
		}

		CSimpleIniA ini;
		ini.SetUnicode();
		if (ini.LoadFile(path.string().c_str()) < 0) {
			WARN("Failed to load {}", path.string());
			return;
		}

		_values.globalMultiplier = static_cast<float>(ini.GetDoubleValue("Drain", "GlobalMultiplier", 2.0));
		_values.excitementPacingEnabled = ini.GetBoolValue("Excitement", "ExcitementPacingEnabled", true);
		_values.postClimaxSlowdownEnabled = ini.GetBoolValue("Excitement", "PostClimaxSlowdownEnabled", true);
		_values.debugLogging = ini.GetBoolValue("Debug", "Logging", false);
	}
}
