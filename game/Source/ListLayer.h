#pragma once
#include "axmol/2d/Layer.h"
#include "axmol/base/Types.h"
#include "axmol/math/Vec2.h"

namespace ax
{
	class Node;
}

// GJListLayer (2.2091 create 0x38db90, init 0x38dcc0): the framed list area with the table border sprites and an
// optional title. mode 1 is the sideways frame (the border rotated by 90 degrees).
class ListLayer : public ax::LayerColor
{
public:
	static ListLayer* create(ax::Node* list, const char* title, ax::Color32 color, ax::Vec2 size, int mode = 0);
	~ListLayer() override;

	// GD m_listView: the list init added (retained there, released by the destructor 0x38dad0)
	ax::Node* _listView = nullptr;

	// GJListLayer::init (0x38dcc0)
	OD_HOOKABLE bool init(ax::Node* list, const char* title, ax::Color32 color, float width, float height, int mode);

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/GJListLayer.inc>
#endif
};
