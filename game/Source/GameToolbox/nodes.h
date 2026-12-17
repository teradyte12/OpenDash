#pragma once
#include "axmol/base/Types.h"
#include "enums.h"
#include "axmol/base/Vector.h"
#include "axmol/platform/PlatformMacros.h"

namespace ax
{
	class Label;
	class Layer;
	class MenuItem;
	class Node;
	class Sprite;
}

namespace GameToolbox
{
	void popSceneWithTransition(float duration, PopTransition type = kPopTransitionFade);
	void limitLabelWidth(ax::Label* label, float width, float normalScale, float minScale = 0);
	ax::Label* createBMFont(const std::string& text, const std::string& font, int width, ax::TextHAlignment alignment);
	void alignItemsHorizontally(const ax::Vector<ax::Node*>& items, float gap, ax::Point position);
	int getHighestChildZ(ax::Node* node);

	// GameToolbox::createProgressBar (Android 2.2091 0x69cfac): a GJ_progressBar_001 black at opacity 125, scaled, holding a
	// fill (addProgressBarFill at z 1) for `percent`
	ax::Sprite* createProgressBar(float scale, int percent, ax::Color32 color);
	// GameToolbox::addProgressBarFill (0x69ce08): another GJ_progressBar_001 scaled 0.992 x 0.86 in `color`, anchored left
	// at ((w - 0.992w) / 2, barH / 2), its texture rect cut to min(w, percent / 100 * w); added to `bar` at `z`
	void addProgressBarFill(ax::Sprite* bar, int percent, ax::Color32 color, int z);

	// GameToolbox::addBackButton (0x6f020): the controllerBtn_B hint (scale 0.7) added to `parent` at the item's position
	// + (28, 10); GD's callers only call it with a controller connected
	OD_HOOKABLE void addBackButton(ax::Layer* parent, ax::MenuItem* menuItem);
	// GameToolbox::addRThumbScrollButton (0x6f100): controllerBtn_RThumb at (screenRight - 24, winHeight / 2 + 80) with
	// edit_upBtn / edit_downBtn (scale 0.7) 22 above and below it
	OD_HOOKABLE void addRThumbScrollButton(ax::Layer* parent);
}