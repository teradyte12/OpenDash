#pragma once
#include <functional>
#include <string>
#include "TableViewCell.h"

namespace ax
{
	class DrawNode;
	class Sprite;
}

class GJGameLevel;

// GD LevelCell (2.2091, a TableViewCell: constructor 0x148990, loadFromLevel 0x148a80, draw 0x14d560): one level row.
// Its contents go in m_mainLayer, its row colour is m_backgroundLayer. CustomListView::getListCell (0x144a40) makes
// it m_width x getCellHeight(type); OpenDash's own screens use create.
class LevelCell : public TableViewCell {
public:
	LevelCell(char const* identifier, float width, float height);   // 0x148990
	// builds a difficulty face (LevelCell, LevelInfoLayer) as GD's GJDifficultySprite (0x3aaf10) when set by a host that has the class
	inline static ax::Sprite* (*createDifficultyFace)(char const* frame) = nullptr;
	GJGameLevel* m_level = nullptr;   // GD m_level (the row's level)
	class MenuItemToggler* _toggler = nullptr;   // +0x248
	class MenuItemSpriteExtra* _button = nullptr;   // +0x230 m_button (the View / Get It / play button)
	ax::DrawNode* _separators = nullptr;          // draw()'s two edge lines (drawn by draw, not a child)
	bool _noSeparators = false;
	// GD m_compactView (+0x260, LevelCell ctor 0x148990: false): CustomListView::getListCell (0x144a40) sets it for list
	// types 26 / 29 / 37, the 50 high rows; loadFromLevel then adds no check box.
	bool _compactView = false;
	bool _compactNoIndex = false;   // +0x241 (list type 37): no list position, the row shifted left
	bool _pickerMode = false;       // +0x240 m_isShareLevel (list type 37): a "Use" button that sends cell action 1
	int _listPosition = 0;          // the level's +0x53c m_listPosition (GJLevelList::getListLevelsArray, from 1)
	class GDMenu* _mainMenu = nullptr;   // m_mainMenu: the row's menu (loadFromLevel 0x148a80, z 3 in m_mainLayer)
	// +0x242 (DailyLevelNode::init 2.2091 0x172f5b sets it): LevelCell::draw (0x14d560) skips the edge lines
	void setNoSeparators() { _noSeparators = true; }
	// LevelCell::draw (0x14d560): unless +0x242, 2 px black (alpha 75) lines along the top and bottom edges
	void axDraw(ax::Renderer* renderer, const ax::Mat4& transform, uint32_t flags) override;

	// a custom song with no SongInfo yet (a level saved before the infos were kept): asked for once, the label updates
	bool _songListener = false;
	~LevelCell() override;

	void updateBGColor(int row);
	// LevelCell::create (2.2091 0x148900: identifier " ") + loadFromLevel, the row width x height
	static LevelCell* create(GJGameLevel* level, float width = 356.f, float height = 90.f);
	// a compact row (getListCell 0x144a40, list types 26 / 29: compact; 37: compact, no index, picker), 50 high
	static LevelCell* createCompact(GJGameLevel* level, float width, int listPosition, bool picker = false);
	bool init(GJGameLevel* level, float width, float height);
	// LevelCell::loadFromLevel (2.2091 0x148a80): (re)builds the row for level
	OD_HOOKABLE void loadFromLevel(GJGameLevel* level);
	// the list's cell delegate (GD m_tableView->m_cellDelegate->cellPerformedAction(cell, listType, action, 0)): the safe's
	// key button (tag 5) sends action 9, its chest (tag 6) action 10 (LevelBrowserLayer::cellPerformedAction 0x3eab00);
	// a picker row's button (+0x240) action 1 (LevelCell::onClick 0x14d200)
	std::function<void(LevelCell*, int action)> _cellAction;
	// FUN_140148cc0: the copy of a safe row's level that opens as a daily (+0x3e0 = the row's +0x584)
	static GJGameLevel* safeLevelCopy(GJGameLevel* level);
	// FUN_140148d30: after a key unlock the row is rebuilt and its old button bursts away
	void playUnlockEffect();
	// LevelCell::loadLocalLevelCell (2.2091 0x14c7f0): the row of a created level (levelType 2)
	OD_HOOKABLE void loadLocalLevelCell();
	// LevelCell::loadCustomLevelCell (2.2091 0x149120): the row of any other level
	OD_HOOKABLE void loadCustomLevelCell();
	// LevelCell::onClick (2.2091 0x14d200): the row's main button
	OD_HOOKABLE void onClick(ax::Object* sender);
	ax::Vec2 _point;   // m_point: the row's button position (the check box goes 50 left of it)
	// LevelCell::loadFromLevel's tail (2.2091 0x148a80): the check box of a level whose browser has a selection strip,
	// 50 left of the button (+0x250). Its callback 0x148c70 flips +0x34b and posts LevelSelectionChangedNotification
	void addSelectToggle(ax::Node* menu, const ax::Vec2& buttonPos);

	// GameToolbox::intToShortString (PC 0x69150): 1.2K / 123K / 1.2M
	static std::string intToShortString(int value);
	// GameStatsManager::getBaseCurrency (PC getBaseCurrencyForLevel 0x1e0480, online levels)
	static int getBaseCurrency(int stars);

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/LevelCell.inc>
#endif
};
