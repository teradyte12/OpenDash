#pragma once

#include <functional>
#include <vector>

#include "PopupLayer.h"

class MenuItemSpriteExtra;
namespace ax
{
	class Sprite;
}

// GD LikeItemLayer (init :380440-380543): "Vote" - like / dislike, sent at once.
class LikeItemLayer : public PopupLayer
{
public:
	static LikeItemLayer* create(int type, int itemID, int special, std::function<void(bool like)> onLiked = nullptr);
	OD_HOOKABLE bool initLayer(int type, int itemID, int special);

private:
	void triggerLike(bool like);
	int _type = 0, _itemID = 0, _special = 0;
	std::function<void(bool)> _onLiked;

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/LikeItemLayer.inc>
#endif
};

// GD RateStarsLayer (init :388539-388713): ten "1".."10" buttons, the matching difficulty face, Submit.
class RateStarsLayer : public PopupLayer
{
public:
	static RateStarsLayer* create(int levelID, bool platformer);

private:
	bool initLayer(int levelID, bool platformer);
	void selectRating(int rating);
	int _levelID = 0;
	int _selected = -1;
	std::vector<MenuItemSpriteExtra*> _stars;
	MenuItemSpriteExtra* _submit = nullptr;
	ax::Sprite* _face = nullptr;
};

// GD RateDemonLayer (init :559458-559596): Easy / Medium / Hard / Insane / Extreme demon faces, Submit.
class RateDemonLayer : public PopupLayer
{
public:
	static RateDemonLayer* create(int levelID);

private:
	bool initLayer(int levelID);
	void selectRating(int rating);
	int _levelID = 0;
	int _selected = -1;
	std::vector<MenuItemSpriteExtra*> _faces;
	MenuItemSpriteExtra* _submit = nullptr;
};
