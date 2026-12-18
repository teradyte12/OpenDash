#pragma once

#include <map>
#include <string>
#include <vector>

#include "axmol/2d/Layer.h"
#include "GJSearchObject.h"

class GDTextInput;
class MenuItemSpriteExtra;

namespace ax
{
	class Scene;
	class Sprite;
	class Label;
}

// GD SearchButton (2.2091 init 0x43b710): a quick-search tile, the GJ_longBtn04 sprite with a bigFont caption and an
// icon centred together as one group
class SearchButton : public ax::Sprite {
public:
	static SearchButton* create(const char* background, const char* label, float labelScale, const char* icon,
		float iconScale);
	bool init(const char* background, const char* label, float labelScale, const char* icon, float iconScale);

	ax::Label* m_label = nullptr;
	ax::Sprite* m_icon = nullptr;

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/SearchButton.inc>
#endif
};

// GD LevelSearchLayer (init :242837-243652): the "Search" screen of Online Levels.
class LevelSearchLayer : public ax::Layer {
public:
	static LevelSearchLayer* create(int mode);
	static ax::Scene* scene(int mode = 0);

	OD_HOOKABLE bool init(int mode);

	// getSearchObject (:241854): a search of `type` with every persisted filter applied
	GJSearchObject* getSearchObject(SearchType type, std::string_view query);

	// demonFilterSelectClosed (:240060): the demon tier picked in DemonFilterSelectLayer
	void demonFilterSelectClosed(int index);

	// clearFilters (0x436d90), public as in GD: the search text stays
	OD_HOOKABLE void clearFilters();

private:
	void onSearch();
	void onSearchUser();
	void onClearFreeSearch();
	void onQuick(SearchType type);
	void onClose();
	void onBack();
	void onSearchMode();
	void onMoreOptions();
	void onSpecialDemon();
	void confirmClearFilters();

public:
	// toggleDifficulty (0x43abe0) / checkDiff (0x43aaf0), public as in GD
	OD_HOOKABLE void toggleDifficulty(ax::Object* sender);
	bool checkDiff(int index) const;
private:
	void toggleDifficultyNum(int index, bool value);
	void toggleTime(int tag);
	void toggleTimeNum(int index, bool value);
	void toggleStar();
	bool checkTime(int index) const;
	void updateSearchLabel();
	void updateSpecialDemon();

	int _mode = 0;
	GDTextInput* _searchField = nullptr;
	ax::Sprite* _starSprite = nullptr;
	std::vector<ax::Sprite*> _diffSprites;
	std::vector<ax::Label*> _lenLabels;
	ax::Sprite* _demonSprite = nullptr;
	MenuItemSpriteExtra* _specialDemonBtn = nullptr;
	std::map<std::string, bool> _state;   // "D%i" / "T%i"
	std::string _placeholder;

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/LevelSearchLayer.inc>
#endif
};
