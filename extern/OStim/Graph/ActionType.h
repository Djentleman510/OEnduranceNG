#pragma once

namespace OStim
{
	class ActionTag;
	class ActionTagVisitor;

	class ActionType
	{
	public:
		virtual const char* getActionID() = 0;

		virtual bool              hasTag(const char* tag) = 0;
		virtual std::uint32_t     getTagCount() = 0;
		virtual ActionTag*        getTag(std::uint32_t index) = 0;
		virtual void              forEachTag(ActionTagVisitor* visitor) = 0;
	};
}
