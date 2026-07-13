#pragma once

namespace OStim
{
	enum Role : std::int32_t
	{
		ACTOR     = 1 << 0,
		TARGET    = 1 << 1,
		PERFORMER = 1 << 2
	};
}
