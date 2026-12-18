#pragma once
#include <memory>
#include <string>
#include <vector>

#include "axmol/2d/Layer.h"
#include "GameLevelManager.h"
#include "SetIDPopup.h"

class GJSearchObject;
class LoadingCircle;
class MenuItemSpriteExtra;
class GJGameLevel;
class GJSelectionStrip;
class LevelCell;
class GDMenu;

namespace ax
{
	class Scene;
	class Sprite;
	class Label;
	class LayerColor;
	namespace ui { class ListView; }
}

// GD LevelBrowserLayer (init :257561-258434) for online level searches
class LevelBrowserLayer : public ax::Layer, public GameLevelManager::LevelManagerDelegate, public SetIDPopupDelegate {
public:
	static ax::Scene* scene(GJSearchObject* search);
	static LevelBrowserLayer* create(GJSearchObject* search);
	// LevelListLayer::scene (0x42b070): one list's page (search type 25 on the list id, 26 on a created list's levels)
	static LevelBrowserLayer* createForList(const std::shared_ptr<GJLevelList>& list);
	OD_HOOKABLE bool init(GJSearchObject* search);
	bool initBrowser(GJSearchObject* search);
	LevelBrowserLayer();   // (out of line: _strip's type is incomplete here)
	~LevelBrowserLayer() override;

	void onEnter() override;
	void onExit() override;

	void loadLevelsFinished(const GameLevelManager::StoredResult& result, const std::string& key) override;
	void loadLevelsFailed(const std::string& key) override;

	// GJSearchObject::getSearchTitle (:256139-256358)
	static std::string getSearchTitle(GJSearchObject* search);

	// The safe (2.2091). safeMode = DAT_1408fe4a4 (starts at 2): 0 vault, 1 uncompleted, 2 time.
	// safeSearchObject = FUN_1403eaf40(type: 0 daily, 1 weekly, 2 event); DailyLevelPage::onTheSafe opens it.
	static int safeMode;
	static GJSearchObject* safeSearchObject(int type);
	static bool isSafeType(int type) { return (type >= 21 && type <= 23) || (type >= 32 && type <= 34); }
	// LevelBrowserLayer::cellPerformedAction (0x3eab00), the safe's two: 9 = a locked row's key button, 10 = its chest
	void cellPerformedAction(LevelCell* cell, int action);
	// LevelBrowserLayer::setupLevelBrowser (2.2091 0x3e5440) on GD's CCArray (the page's levels, or the users of a user
	// search; nullptr for anything else and for no result): Geode builds make the array and call it, it builds the list
	OD_HOOKABLE void setupLevelBrowserGD(ax::Object* levels);

	// public as in GD: loadPage (0x3e4290); onGoToPage (0x3e64d0): SetIDPopup tag 3 with this as its delegate;
	// setIDPopupClosed (0x3e66b0): tag 4 = the folder, any other = the page
	OD_HOOKABLE void loadPage(GJSearchObject* search);
	OD_HOOKABLE void onGoToPage(ax::Object* sender);
	OD_HOOKABLE void setIDPopupClosed(SetIDPopup* popup, int value) override;

private:
	void setupLevelBrowser(const GameLevelManager::StoredResult* result);
	void setupLevelBrowserImpl(const GameLevelManager::StoredResult* result);
	const GameLevelManager::StoredResult* _setupResult = nullptr;   // what setupLevelBrowserGD builds the list from
	bool initList();                  // LevelListLayer::init (0x42b2b0)
	void updateStatsArt();            // LevelListLayer::updateStatsArt (0x42cf30)
	void updateListSideButtons();     // LevelListLayer::updateSideButtons (0x42fa60)
	// LevelListLayer::updateResultArray (0x42eef0) -> GJLevelList::getListLevelsArray (0x272e00): the list's levels in
	// its order, each the saved level, else the loaded one, else a placeholder named by its id
	std::vector<GJGameLevel*> listLevels(const GameLevelManager::StoredResult* result);
	void onGoToFolder();   // 0x3e65f0 -> setIDPopupClosed 0x3e66b0, tag 4
	void goToPage(int value);
	void goToFolder(int value);
	void onGoToLastPage();   // 0x3e6450
	void onSearch();         // 0x3e8e50 -> setTextPopupClosed 0x3e9100
	void onClearSearch();    // 0x3e8db0
	void onMyOnlineLevels(); // 0x3e8420
	void onLocalMode();      // 0x3e8220: My Levels <-> My Lists
	void onImport();         // 0x3e9ae0 + 0x3e9b20
	void onSelectAll();      // 0x3ea130
	void onDeleteSelected(); // 0x3e9560 -> FLAlert_Clicked tag 5 -> 0x3e9e30
	void onExportSelected(); // 0x3e9700 + 0x3e97c0
	void onDeleteAll();
	void onRemoveAllFavorites();
	void onSavedMode();
	void onFavorites();
	void onSaved();
	void openSavedScreen(int type);
	std::vector<GJGameLevel*> savedLevelsMatchingSearch(bool favorites) const;
	int selectedCount() const;   // 0x3ea240
	void updateSelection();      // 0x3ea210: LevelSelectionChangedNotification
	void setupPageInfo(const GameLevelManager::PageInfo& info);
	void updatePageLabel();
	void onNextPage();
	void onPrevPage();
	void onRefresh();
	void onInfo();
	void onNew();   // 0x3e7d60
	void onBack();
	void onSafeMode(int mode);       // FUN_1403eafa0 (the vault / uncompleted / time buttons, tags 0-2)
	void updateSafeBackground();     // FUN_1403eb1e0
	void onSafeChest(LevelCell* cell);   // FUN_1403eb250 (action 10)
	void reloadKeepingScroll();      // FUN_1403eb550
	void recallClicked(bool unlock); // FLAlert_Clicked tag 7 (DailyRecallUnlockPopup)

	GJSearchObject* _searchObject = nullptr;
	LoadingCircle* _loading = nullptr;
	ax::LayerColor* _list = nullptr;
	ax::ui::ListView* _listView = nullptr;
	MenuItemSpriteExtra* _prevBtn = nullptr;
	MenuItemSpriteExtra* _nextBtn = nullptr;
	MenuItemSpriteExtra* _pageBtn = nullptr;
	MenuItemSpriteExtra* _refreshBtn = nullptr;
	MenuItemSpriteExtra* _lastPageBtn = nullptr;      // +0x278
	MenuItemSpriteExtra* _clearSearchBtn = nullptr;   // +0x280
	std::unique_ptr<GJSelectionStrip> _strip;         // +0x2c8
	std::vector<GJGameLevel*> _pageLevels;            // +0x290 the levels on the page
	int _lastPage = 0;                                // +0x2e8
	ax::Label* _pageLabel = nullptr;
	ax::Label* _folderLabel = nullptr;   // +0x2b8
	MenuItemSpriteExtra* _folderBtn = nullptr;   // +0x2c0
	ax::Label* _countLabel = nullptr;
	ax::Node* _noInternet = nullptr;
	int _total = 0, _offset = 0, _count = 0;
	std::shared_ptr<GJLevelList> _levelList;
	ax::Node* _emptyText = nullptr;
	ax::Sprite* _background = nullptr;            // +0x320 GJ_gradientBG
	ax::Node* _safeModeNodes[3] = {};             // +0x328 / +0x330 / +0x338 (FUN_14006c4d0 nodes)
	bool _restoreScroll = false;                  // +0x308 (FUN_1403eb550): the next list starts at
	float _restoreScrollY = 0.f;                  //   the old list's scroll position
	GJGameLevel* _recallLevel = nullptr;          // +0x100 of the delegate part (a1[35]): the level being unlocked
	bool _listPage = false;                       // +0x2fc: the list page (no page arrows, count or page button)
	int _listHeight = 0;                          // +0x300: the table's height when above 0 (else 220)
	float _listYOffset = 0.f;                     // +0x304: added to the table's y
	bool _cached = false;                         // loadPage keeps the table while it loads
	GDMenu* _listMenu = nullptr;                  // LevelListLayer m_buttonMenu
	MenuItemSpriteExtra* _likeBtn = nullptr;      // m_likeButton
	ax::Sprite* _listDiffSprite = nullptr;        // m_diffSprite
	ax::Sprite* _listFeatureSprite = nullptr;     // m_featureSprite
	std::vector<ax::Node*> _statsNodes;           // m_objects: what updateStatsArt adds
	bool _listExited = false;                     // m_exited
	// getListLevelsArray's placeholders (a level neither saved nor loaded: only its id), kept while the page lives
	std::vector<std::unique_ptr<GJGameLevel>> _placeholderLevels;

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/LevelBrowserLayer.inc>
#endif
};
