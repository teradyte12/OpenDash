#pragma once

#include <initializer_list>
#include "axmol/2d/Menu.h"

namespace ax
{
	class PointerEvent;
	class MenuItem;
}

// cocos2d::CCMenu as GD ships it (itemForTouch, 2.2081 libcocos2d 0x59779): exact rects first, then rects grown by m_fSizeMult (+0x174)
// only when above 1 (the 2.206 dump's "raise to 1.2" is wrong). Hit tests go through the default camera (menus work in the PlayLayer HUD).
class GDMenu : public ax::Menu
{
public:
	static GDMenu* create();
	// CCMenu::create(item, ..., nullptr): the items added at z 0, 1, 2...
	static GDMenu* createWithItems(std::initializer_list<ax::MenuItem*> items);

	// The pointer's position in world space (camera offset applied).
	static ax::Vec2 pointerToWorld(ax::PointerEvent* event);
	static float sizeMultOf(ax::MenuItem* item);
	// Web build only (OpenDash, not GD): the page's mouse cursor follows what is under it - a pointer over an enabled
	// button, a text cursor over a text box, the arrow elsewhere. No-op on other platforms.
	static void installWebCursor();

protected:
	ax::MenuItem* hitTestItem(ax::PointerEvent* event, const ax::Camera* camera, ax::Vec3* outHitPoint) override;
};
