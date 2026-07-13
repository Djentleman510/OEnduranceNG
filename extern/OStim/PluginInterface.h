#pragma once

#include <cstdint>

namespace OStim
{
	class PluginInterface
	{
	public:
		PluginInterface() = default;
		virtual ~PluginInterface() = default;

		virtual std::uint32_t getVersion() = 0;
	};
}
