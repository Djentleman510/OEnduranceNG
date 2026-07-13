#pragma once

namespace OStim
{
	class NodeTagVisitor
	{
	public:
		virtual void visit(class NodeTag* tag) = 0;
	};
}
