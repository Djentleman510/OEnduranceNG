#pragma once

namespace OStim
{
	class NodeActorVisitor
	{
	public:
		virtual void visit(class NodeActor* actor) = 0;
	};
}
