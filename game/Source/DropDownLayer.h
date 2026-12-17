#pragma once
#include "axmol/2d/Layer.h"

class ListLayer;
class MenuItemSpriteExtra;

namespace ax
{
	class Node;
}

// cocos GJDropDownLayer: a shade with a main layer that slides in from the top (list, back arrow, chains)
class DropDownLayer : public ax::LayerColor {
protected:
	// builds the layer around `scrollLayer` (the list GD's GJListLayer gets): init(label, height, false) with it
	virtual bool init(ax::Node* scrollLayer, const char* label, float height = 220.f);
	ax::Node* _initList = nullptr;   // the list the next init(title, height, noBack) puts in the list layer
	virtual void customSetup() {}
	MenuItemSpriteExtra* _backBtn = nullptr;
	// GJDropDownLayer m_endPosition / m_startPosition: where the main layer rests / waits above the screen
	ax::Vec2 _endPosition;
	ax::Vec2 _startPosition;
public:
	ax::Layer* _dropLayer = nullptr;   // m_mainLayer
	ax::Node* _backMenu = nullptr;     // m_buttonMenu (the back arrow's menu)
	ListLayer* _listLayer = nullptr;   // m_listLayer

	// GJDropDownLayer::init (2.2091 0x35f960); noBack only skips the controller back button, which OpenDash has not
	OD_HOOKABLE bool init(const char* title, float height, bool noBack);

	static DropDownLayer* create(ax::Node* scrollLayer, const char* label, float height = 220.f);
	void showLayer(bool attachToScene = true, bool bounce = false);
	void hideLayer();
	virtual void hideBackButton();
	void keyBackClicked();
	// GJDropDownLayer::layerHidden: the hide animation ended (default: removed)
	virtual void layerHidden();

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/GJDropDownLayer.inc>
#endif
};
