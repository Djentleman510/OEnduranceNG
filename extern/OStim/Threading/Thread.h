#pragma once

#include "../Graph/Node.h"
#include "ThreadActorVisitor.h"

#include <cstdint>

namespace OStim
{
	class ThreadActor;

	class Thread
	{
	public:
		// --- ABI version 1 ---
		virtual std::int32_t  getThreadID() = 0;
		virtual bool          isPlayerThread() = 0;
		virtual std::uint32_t getActorCount() = 0;
		virtual ThreadActor*  getActor(std::uint32_t position) = 0;
		virtual void          forEachThreadActor(ThreadActorVisitor* visitor) = 0;
		virtual Node*         getCurrentNode() = 0;

		// --- ABI version 3 ---
		virtual FurnitureType* getFurnitureType() = 0;
		virtual void*          getFurnitureObject() = 0;
	};
}
