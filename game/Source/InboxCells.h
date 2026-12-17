#pragma once
#include <functional>
#include <string>

#include "GJNotification.h"
#include "GJUserMessage.h"
#include "axmol/ui/Widget.h"

namespace ax
{
	class Layer;
	class Label;
}
class MenuItemToggler;

// GJMessageCell (2.209 0x15b420-0x15c640): one 340 x 50 row of the legacy inbox list.
// TODO(decomp): onViewMessage's markAsRead request and the zebra row background (createFriendRowEdges is kept).
class GJMessageCell : public ax::ui::Widget
{
public:
	std::function<void(const GJUserMessage&)> onView;
	std::function<void(const GJUserMessage&)> onDelete;
	std::function<void(const GJUserMessage&, bool selected)> onToggle;
	std::function<void(const GJUserMessage&)> onViewProfile;

	GJUserMessage message;
	bool selected = false;

	static GJMessageCell* create(const GJUserMessage& msg, int index, float width = 340.f, float height = 50.f);
	bool init(const GJUserMessage& msg, int index, float width, float height);
	// GJMessageCell::loadFromMessage (2.2091 0x15caa0): copies the message and rebuilds the row in _mainLayer
	OD_HOOKABLE void loadFromMessage(GJUserMessage* msg);
	void setSelected(bool on);

	ax::Layer* _mainLayer = nullptr;          // TableViewCell m_mainLayer (+0x220): the row's container
	MenuItemToggler* _toggler = nullptr;      // m_toggler: the selection checkbox
	float _width = 0.f, _height = 0.f;        // TableViewCell m_width / m_height

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/GJMessageCell.inc>
#endif
};

// GJNotificationCell (2.209 0x159740-0x15af90): one 340 x 40 notification row; icon by type, the decoded body, the
// age, and a reward button for rewardable types. TODO(decomp): the mute confirm and other branches, see init().
class GJNotificationCell : public ax::ui::Widget
{
public:
	std::function<void(const GJNotification&)> onClaim;

	GJNotification notification;

	static GJNotificationCell* create(const GJNotification& n, int index, float width = 340.f, float height = 40.f);
	bool init(const GJNotification& n, int index, float width, float height);
};
