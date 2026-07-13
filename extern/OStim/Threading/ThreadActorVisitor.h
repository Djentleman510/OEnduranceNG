#pragma once

namespace OStim
{
	class ThreadActorVisitor
	{
	public:
		virtual void visit(class ThreadActor* actor) = 0;
	};

	class FurnitureType
	{
	public:
		virtual const char* getFurnitureID() = 0;
	};
}
