#pragma once

namespace OStim
{
	class ActionVisitor
	{
	public:
		virtual void visit(class Action* action) = 0;
	};
}
