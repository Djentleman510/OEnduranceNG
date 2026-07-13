#pragma once

namespace OStim
{
	class NodeActorTag;
	class NodeActorTagVisitor;

	class NodeActor
	{
	public:
		virtual bool              hasTag(const char* tag) = 0;
		virtual std::uint32_t     getTagCount() = 0;
		virtual NodeActorTag*     getTag(std::uint32_t index) = 0;
		virtual void              forEachTag(NodeActorTagVisitor* visitor) = 0;
	};
}
