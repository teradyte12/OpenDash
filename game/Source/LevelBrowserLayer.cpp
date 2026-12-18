#include "LevelBrowserLayer.h"
#ifdef OD_GEODE_HOST
#include "../../geode/sdk/loader/include/Geode/opendash/cocos/CCArray.hpp"   // GD's CCArray (setupLevelBrowserGD)
#endif
#include "WindowLayout.h"
#include "RewardUnlockLayer.h"
#include "GetGJRewards.h"
#include "GameManager.h"
#include "GJAccountManager.h"
#include "GJSelectionStrip.h"
#include "ButtonSprite.h"
#include "TextAlertPopup.h"
#include "editor/AutoBackup.h"
#include "editor/LocalLevelExport.h"
#include "axmol/base/CustomEvent.h"
#include "axmol/base/CustomEventListener.h"
#include <cmath>
#include "editor/LevelPagePopups.h"
#include "EditLevelLayer.h"
#include "axmol/2d/Transition.h"
#include "LocalLevelManager.h"
#include "LevelListLayer.h"
#include "AltDirector.h"
#include "MenuLayer.h"
#include "MenuItemToggler.h"
#include "GameToolbox/scenetime.h"

#include <fmt/format.h>

#include "AlertLayer.h"
#include "GDMenu.h"
#include "GJGameLevel.h"
#include "GJSearchObject.h"
#include "CreatorDestinations.h"
#include "GJMapPack.h"
#include "LevelCell.h"
#include "MapPackCell.h"
#include "InfoLayer.h"
#include "OnlineCells.h"
#include "SetIDPopup.h"
#include "GJUserScore.h"
#include "AlertLayer.h"
#include "RatePopups.h"
#include "MusicDownloadManager.h"
#include "TextArea.h"
#include "ProfilePage.h"
#include "LoadingCircle.h"
#include "MenuItemSpriteExtra.h"
#include "OnlineUI.h"
#include "GDTextInput.h"
#include "axmol/2d/Label.h"
#include "axmol/2d/Layer.h"
#include "axmol/2d/Sprite.h"
#include "axmol/base/Director.h"
#include "axmol/base/EventDispatcher.h"
#include "axmol/base/KeyboardEventListener.h"
#include "axmol/scene/Scene.h"
#include "axmol/ui/ListView.h"
#include "GameToolbox/getTextureString.h"
#include "GameToolbox/nodes.h"
#include "GameToolbox/audio.h"
#include "GameStatsManager.h"
#include "CCSpriteGrayscale.h"
#include "InfoAlertButton.h"
#include "PopupLayer.h"
#include "axmol/ui/Scale9Sprite.h"

USING_NS_AX;

// the LevelCell a list item holds (setupLevelBrowser wraps each one)
static LevelCell* levelCellOf(Node* item)
{
	if (!item)
		return nullptr;
	for (Node* child : item->getChildren())
		if (auto* cell = dynamic_cast<LevelCell*>(child))
			return cell;
	return nullptr;
}

// LevelBrowserLayer::scene (2.2091): a scene holding the browser for this search
ax::Scene* LevelBrowserLayer::scene(GJSearchObject* search)
{
	auto root = ax::Scene::create();
	root->addChild(create(search));
	return WindowLayout::rebuildable(root, [search] { return LevelBrowserLayer::scene(search); });
}

LevelBrowserLayer* LevelBrowserLayer::create(GJSearchObject* search)
{
	auto browser = new (std::nothrow) LevelBrowserLayer();
	if (!browser) return nullptr;
	if (!browser->init(search))
	{
		delete browser;
		return nullptr;
	}
	browser->autorelease();
	return browser;
}

LevelBrowserLayer* LevelBrowserLayer::createForList(const std::shared_ptr<GJLevelList>& list)
{
	auto ret = new (std::nothrow) LevelBrowserLayer();
	ret->_levelList = list;
	if (ret->initList())
	{
		ret->autorelease();
		return ret;
	}
	AX_SAFE_DELETE(ret);
	return nullptr;
}

LevelBrowserLayer::LevelBrowserLayer() = default;

LevelBrowserLayer::~LevelBrowserLayer()
{
	auto glm = GameLevelManager::getInstance();
	if (glm->_levelManagerDelegate == this)
		glm->_levelManagerDelegate = nullptr;
	AX_SAFE_RELEASE(_searchObject);
}

// getSearchTitle 0x3e5750: the title of a local list, then " (%i)" / " (%i: %s)" in a folder
static std::string folderTitle(std::string title, GJSearchObject* search, bool created)
{
	if (search->_folder > 0)
	{
		const std::string name = GameLevelManager::getInstance()->getFolderName(search->_folder, created);
		title += name.empty() ? fmt::format(" ({})", search->_folder) : fmt::format(" ({}: {})", search->_folder, name);
	}
	return title;
}

std::string LevelBrowserLayer::getSearchTitle(GJSearchObject* search)
{
	switch (search->_screenID)
	{
	case kGJSearchTypeSavedLevels: return folderTitle("Saved Levels", search, false);
	case kGJSearchTypeFavouriteLevels: return folderTitle("Favorite Levels", search, false);
	case kGJSearchTypeMyLevels: return folderTitle("My Levels", search, true);
	case (SearchType)0x66: return folderTitle("My Lists", search, false);
	case (SearchType)0x67: return folderTitle("Favorite Lists", search, false);
	case kGJSearchTypeMapPack: return "Map Packs";
	case kGJSearchTypeUsers: return "Find Users";
	case kGJSearchTypeFeatured:
	case kGJSearchTypeHallOfFame:
	case kGJSearchTypeFeaturedGDW: return " ";
	// 2.2091 getSearchTitle 0x3e5750: " " for the safe (0x15-0x17, 0x20-0x22)
	case kGJSearchTypeDailySafe:
	case kGJSearchTypeWeeklySafe:
	case kGJSearchTypeEventSafe:
	case kGJSearchTypeType32:
	case kGJSearchTypeType33:
	case kGJSearchTypeType34: return " ";
	case (SearchType)25:
	case (SearchType)26: return " ";
	default: return search->_searchMode == 1 ? "Online Lists" : "Online Levels";
	}
}

// GJListLayer::init (0x38dcc0), type 1: the top and bottom are side sprites turned 90 degrees, with four corners
static LayerColor* createListFrameLayer(Node* list, const std::string& title, Color32 color, float w, float h)
{
	auto layer = LayerColor::create(color, w, h);
	auto bottom = Sprite::createWithSpriteFrameName("GJ_table_side_001.png");
	bottom->setPosition({w * 0.5f, -10.f});
	layer->addChild(bottom, 10);
	auto top = Sprite::createWithSpriteFrameName("GJ_table_side_001.png");
	top->setPosition({w * 0.5f, (h - 5.f) + 20.f});
	top->setAnchorPoint({0.5f, 0.5f});
	layer->addChild(top, 10);
	top->setScaleY((w - 2.f) / top->getTextureRect().size.height);
	top->setRotation(90.f);
	top->setPosition({w * 0.5f, (h - 14.f) + 20.f});
	bottom->setScaleY((w - 2.f) / bottom->getTextureRect().size.height);
	bottom->setRotation(-90.f);
	bottom->setPosition({w * 0.5f, -6.f});
	// top-left, top-right, bottom-left, bottom-right
	const Vec2 corners[4] = {{-5.f, h + 6.f}, {w + 5.f, h + 6.f}, {-5.f, -6.f}, {w + 5.f, -6.f}};
	for (int i = 0; i < 4; i++)
	{
		auto corner = Sprite::createWithSpriteFrameName("GJ_table_corner_001.png");
		layer->addChild(corner, 11);
		corner->setPosition(corners[i]);
		corner->setFlippedX(i == 1 || i == 3);
		corner->setFlippedY(i >= 2);
	}
	auto left = Sprite::createWithSpriteFrameName("GJ_table_side_001.png");
	left->setAnchorPoint({0.f, 0.f});
	layer->addChild(left, 9);
	left->setPosition({-20.f, 1.f});
	left->setScaleY((h - 2.f) / left->getTextureRect().size.height);
	auto right = Sprite::createWithSpriteFrameName("GJ_table_side_001.png");
	right->setAnchorPoint({1.f, 0.f});
	layer->addChild(right, 9);
	right->setPosition({w + 20.f, 1.f});
	right->setScaleY(left->getScaleY());
	right->setFlippedX(true);
	auto label = Label::createWithBMFont(GameToolbox::getTextureString("bigFont.fnt"), title);
	layer->addChild(label, 11);
	GameToolbox::limitLabelWidth(label, 280.f, 0.8f, 0.f);
	label->setPosition(top->getPosition() + Vec2(0.f, 3.f));
	if (list)
		layer->addChild(list, 6);
	return layer;
}

// GJListLayer::init (:340867-341058): the brown 356 x h table with the top/bottom/side frame sprites
static LayerColor* createListLayer(Node* list, const std::string& title, Color32 color, float w, float h)
{
	auto layer = LayerColor::create(color, w, h);
	auto bottom = Sprite::createWithSpriteFrameName("GJ_table_bottom_001.png");
	bottom->setPosition({w / 2, -10.f});
	layer->addChild(bottom, 10);
	auto top = Sprite::createWithSpriteFrameName(title.empty() ? "GJ_table_top02_001.png" : "GJ_table_top_001.png");
	top->setPosition({w / 2, h + 15.f});
	layer->addChild(top, 10);
	auto left = Sprite::createWithSpriteFrameName("GJ_table_side_001.png");
	left->setAnchorPoint({0.f, 0.f});
	left->setPosition({-20.f, 0.f});
	left->setScaleY(h / left->getContentSize().height);
	layer->addChild(left, 9);
	auto right = Sprite::createWithSpriteFrameName("GJ_table_side_001.png");
	right->setAnchorPoint({1.f, 0.f});
	right->setPosition({w + 20.f, 0.f});
	right->setScaleY(left->getScaleY());
	right->setFlippedX(true);
	layer->addChild(right, 9);
	if (!title.empty())
	{
		auto label = Label::createWithBMFont(GameToolbox::getTextureString("bigFont.fnt"), title);
		GameToolbox::limitLabelWidth(label, 280.f, 0.8f, 0.f);
		label->setPosition(top->getPosition() + Vec2(0.f, 3.f));
		layer->addChild(label, 11);
	}
	if (list)
		layer->addChild(list, 6);
	return layer;
}

// a search's browser; the list page (createForList) has its own initList. (Clearing the list also keeps init from
// being a bare jump to initBrowser, which a hook on init would follow.)
bool LevelBrowserLayer::init(GJSearchObject* search)
{
	_levelList.reset();
	return initBrowser(search);
}

bool LevelBrowserLayer::initBrowser(GJSearchObject* search)
{
	if (!ax::Layer::init())
		return false;
	_searchObject = search;
	_searchObject->retain();

	const Size win = Director::getInstance()->getCanvasSize();
	const float W = win.width, H = win.height;
	const float sL = OnlineUI::screenLeft(), sR = OnlineUI::screenRight();
	const float sT = OnlineUI::screenTop(), sB = OnlineUI::screenBottom();

	_background = OnlineUI::addBackground(this, -2);   // :257855-257898 (2.2091: +0x320)
	updateSafeBackground();                             // 2.2091 init: FUN_1403eb1e0 right after it
	const bool safeScreen = isSafeType((int)search->_screenID);
	// 2.2091 init 0x3e2000: the arrows' line (and the page button 122 above it) is 30 lower in the safe
	const float arrowsY = safeScreen ? H * 0.5f - 30.f : H * 0.5f;

	// back (:257899-257925)
	auto backBtn = OnlineUI::item("GJ_arrow_01_001.png", [this](Node*) { onBack(); });
	backBtn->setSizeMult(1.6f);
	auto backMenu = GDMenu::create();
	backMenu->addChild(backBtn);
	addChild(backMenu, 1);
	backMenu->setPosition({sL + 24.f, sT - 23.f});

	// page arrows + page button (:257926-258002)
	auto menu = GDMenu::create();
	addChild(menu, 10);
	_prevBtn = OnlineUI::item("GJ_arrow_03_001.png", [this](Node*) { onPrevPage(); });
	_prevBtn->setSizeMult(2.f);
	menu->addChild(_prevBtn);
	_prevBtn->setPosition(OnlineUI::toMenu(menu, {sL + 24.f, arrowsY}));
	auto nextSpr = Sprite::createWithSpriteFrameName("GJ_arrow_03_001.png");
	nextSpr->setFlippedX(true);
	_nextBtn = OnlineUI::item(nextSpr, [this](Node*) { onNextPage(); });
	_nextBtn->setSizeMult(2.f);
	menu->addChild(_nextBtn);
	_nextBtn->setPosition(OnlineUI::toMenu(menu, {sR - 24.f, arrowsY}));

	auto pageSpr = Sprite::create(GameToolbox::getTextureString("GJ_button_02.png"));
	_pageLabel = Label::createWithBMFont(GameToolbox::getTextureString("bigFont.fnt"), "1");
	pageSpr->addChild(_pageLabel, 1);
	_pageLabel->setPosition({pageSpr->getContentSize().width * 0.5f, pageSpr->getContentSize().height * 0.5f + 1.f});
	pageSpr->setScale(0.7f);
	_pageBtn = OnlineUI::item(pageSpr, [this](Node* sender) { onGoToPage(static_cast<ax::Object*>(sender)); });
	_pageBtn->setSizeMult(1.2f);
	menu->addChild(_pageBtn);
	_pageBtn->setPosition(OnlineUI::toMenu(menu, {sR - 24.f + 1.f, arrowsY + 122.f}));
	updatePageLabel();
	_prevBtn->setVisible(false);
	_nextBtn->setVisible(false);
	_pageBtn->setVisible(false);

	const int type = (int)search->_screenID;
	const bool localScreen = type == 98 || type == 0x66;
	const float H2 = H * 0.5f;

	// the folder button (+0x2c0), 35 under the page button: only the local screens reach this part of init
	if (search->isLevelSearchObject() && (localScreen || type == 99 || type == 100 || type == 103))
	{
		auto spr = Sprite::createWithSpriteFrameName("gj_folderBtn_001.png");
		_folderLabel = Label::createWithBMFont(GameToolbox::getTextureString("bigFont.fnt"), "0");
		spr->addChild(_folderLabel, 1);
		_folderLabel->setPosition({spr->getContentSize().width * 0.5f, spr->getContentSize().height * 0.5f + 0.5f});
		auto folder = OnlineUI::item(spr, [this](Node*) { onGoToFolder(); });
		_folderBtn = folder;
		menu->addChild(folder);
		folder->setPosition(_pageBtn->getPosition() + Vec2(0.f, -35.f));
	}

	if (localScreen || type == 99 || type == 100 || type == 103)
	{
		// last page (+0x278): two GJ_arrow_02 at 0.4 (the child at (15, 0) from the parent's origin), page button + (-2, -65)
		auto last = Sprite::createWithSpriteFrameName("GJ_arrow_02_001.png");
		last->setScale(0.4f);
		auto last2 = Sprite::createWithSpriteFrameName("GJ_arrow_02_001.png");
		last->addChild(last2, 1);
		last2->setPosition(last->getContentSize() * 0.5f + Size(15.f / 0.4f, 0.f));
		last2->setFlippedX(true);
		last->setFlippedX(true);
		_lastPageBtn = OnlineUI::item(last, [this](Node*) { onGoToLastPage(); });
		_lastPageBtn->setSizeMult(1.2f);
		menu->addChild(_lastPageBtn);
		_lastPageBtn->setPosition(_pageBtn->getPosition() + Vec2(-2.f, -65.f));

		// find + clear (+0x280), x 24 from the left, y = page arrows' line + 122 - 30
		auto find = OnlineUI::item("gj_findBtn_001.png", [this](Node*) { onSearch(); });
		menu->addChild(find);
		find->setPosition(OnlineUI::toMenu(menu, {sL + 24.f, H2 + 122.f - 30.f}));
		_clearSearchBtn = OnlineUI::item("gj_findBtnOff_001.png", [this](Node*) { onClearSearch(); });
		menu->addChild(_clearSearchBtn);
		_clearSearchBtn->setPosition(find->getPosition() + Vec2(0.f, -35.f));
		_clearSearchBtn->setVisible(false);
	}

	// loading circle (init 0x3e2000: after the page arrows), hidden until a page loads
	_loading = LoadingCircle::create();
	addChild(_loading, 105);
	_loading->setVisible(false);

	// m_countText: "%i to %i of %i"
	_countLabel = Label::createWithBMFont(GameToolbox::getTextureString("goldFont.fnt"), " ");
	addChild(_countLabel);
	_countLabel->setAnchorPoint({1.f, 1.f});
	_countLabel->setPosition({sR - 7.f, sT - 3.f});
	_countLabel->setScale(0.6f);

	// m_noInternet (init 0x3e2b4a): a TextArea at scale 0.6
	auto noInternet = TextArea::create("No <cg>Internet</c> connection!", "bigFont.fnt", 1.f, 600.f, {0.5f, 1.f}, 20.f);
	noInternet->setPosition({W / 2, H / 2 + 10.f});
	noInternet->setScale(0.6f);
	addChild(noInternet, 2);
	noInternet->setVisible(false);
	_noInternet = noInternet;

	// the header: the safe's label 13 right of centre, or the featured / top lists / weekly / bonus label, z 2
	{
		const char* header = nullptr;
		float headerX = W / 2;
		if (safeScreen)
		{
			header = "theSafeLabel_001.png";
			headerX = W / 2 + 13.f;
		}
		else if (type == 6 && search->_searchMode == 1)
			header = "topListsLabel_001.png";
		else if (type == 6 || type == 17)
			header = "featuredLabel_001.png";
		else if (type == 28)
			header = "weeklyLevelsLabel_001.png";
		else if (type == 29)
			header = "bonusLevelsLabel_001.png";
		if (header)
		{
			auto banner = Sprite::createWithSpriteFrameName(header);
			addChild(banner, 2);
			banner->setPosition({headerX, H / 2 + 110.f + 24.f});
		}
	}

	// the selection strip (+0x2c8): My Levels, Saved and Favorites; export only on My Levels
	if (type == 98 || type == 99 || type == 100)
	{
		auto smenu = GDMenu::create();
		addChild(smenu, 2);   // init 0x3e2000: stays at the centre
		_strip = std::make_unique<GJSelectionStrip>(smenu, this, Vec2(W * 0.5f - 150.f, H * 0.5f - 121.5f), 0.715f,
			[this](Node*) { onSelectAll(); });
		_strip->addCountLabel(27.f, 10);
		if (type == 98)
			_strip->addSelectionButton(_strip->addButton("threadBtn_export_001.png", 53.f, [this](Node*) { onExportSelected(); }, 1.4f));
		auto del = _strip->addButton("threadBtn_delete_001.png", type == 98 ? 79.f : 53.f, [this](Node*) { onDeleteSelected(); }, 1.2f);
		del->setTag(5);
		_strip->addSelectionButton(del);
		_strip->update(0);
		auto listener = EventListenerCustom::create("LevelSelectionChangedNotification", [this](EventCustom*) { updateSelection(); });
		_eventDispatcher->addEventListenerWithSceneGraphPriority(listener, this);
	}

	if (localScreen)
	{
		// My Levels / My Lists: New at the bottom-right corner, the others around it; no info button
		auto nmenu = GDMenu::create();
		addChild(nmenu, 2);
		auto spr = Sprite::createWithSpriteFrameName("GJ_newBtn_001.png");
		auto newBtn = OnlineUI::item(spr, [this](Node*) { onNew(); });
		nmenu->addChild(newBtn);
		const float off = spr->getContentSize().width * 0.5f + 4.f;
		// the menu sits on the corner with New at its origin (init 0x3e2000)
		nmenu->setPosition({sR - off, sB + off});
		auto gm = GameManager::getInstance();
		const bool gated = gm->getGameVariable("0218") || gm->getGameVariable("0219") || gm->getGameVariable("0077");
		auto am = GJAccountManager::sharedState();
		if (!gated && (am->getUserID() != 0 || am->getAccountID() != 0))
		{
			auto server = OnlineUI::item("GJ_myServerBtn_001.png", [this](Node*) { onMyOnlineLevels(); });
			nmenu->addChild(server);
			server->setPosition(OnlineUI::toMenu(nmenu, {sL + off, sB + off}));
		}
		if (type == 98)
		{
			auto import = OnlineUI::item("GJ_importBtn_001.png", [this](Node*) { onImport(); });
			nmenu->addChild(import);
			import->setPosition(OnlineUI::toMenu(nmenu, {sL + off - 5.f, sB + off + 46.f}));
			auto backups = OnlineUI::item("GJ_manageBackupBtn_001.png", [this](Node*) { showAutoBackupPopup(_searchObject->_folder); });
			nmenu->addChild(backups);
			backups->setPosition(OnlineUI::toMenu(nmenu, {sL + off - 5.f, sB + off + 82.f}));
			// LevelsImportedNotification: a restored backup
			_eventDispatcher->addEventListenerWithSceneGraphPriority(
				EventListenerCustom::create("LevelsImportedNotification", [this](EventCustom*) { loadPage(_searchObject); }), this);
		}
		if (!gated)
		{
			auto view = Sprite::createWithSpriteFrameName(type == 98 ? "GJ_viewListsBtn_001.png" : "GJ_viewLevelsBtn_001.png");
			view->setScale(0.8f);
			auto viewBtn = OnlineUI::item(view, [this](Node*) { onLocalMode(); });
			nmenu->addChild(viewBtn);
			viewBtn->setPosition(newBtn->getPosition() + Vec2(2.f, 52.f));
		}
	}
	else if (type == 99 || type == 100 || type == 103)
	{
		// Saved / Favorites / Favorite Lists: delete all (the others: remove all favorites) at the bottom-right corner,
		// the levels / lists switch above it, and (not on the lists) the heart that goes to the other one at the bottom-left
		const bool favorites = type != 99;
		auto dmenu = GDMenu::create();
		addChild(dmenu, 2);
		auto spr = Sprite::createWithSpriteFrameName("GJ_deleteBtn_001.png");
		auto delBtn = OnlineUI::item(spr, [this, favorites](Node*) { favorites ? onRemoveAllFavorites() : onDeleteAll(); });
		dmenu->addChild(delBtn);
		const float off = spr->getContentSize().width * 0.5f + 4.f;
		dmenu->setPosition({sR - off, sB + off});
		auto gm = GameManager::getInstance();
		if (!gm->getGameVariable("0218") && !gm->getGameVariable("0219") && !gm->getGameVariable("0077"))
		{
			auto view = Sprite::createWithSpriteFrameName(type == 103 ? "GJ_viewLevelsBtn_001.png" : "GJ_viewListsBtn_001.png");
			view->setScale(0.8f);
			auto viewBtn = OnlineUI::item(view, [this](Node*) { onSavedMode(); });
			dmenu->addChild(viewBtn);
			viewBtn->setPosition(delBtn->getPosition() + Vec2(2.f, 52.f));
		}
		if (type != 103)
		{
			auto heart = OnlineUI::item(favorites ? "gj_heartOff_001.png" : "gj_heartOn_001.png",
				[this, favorites](Node*) { favorites ? onSaved() : onFavorites(); });
			heart->setSizeMult(1.1f);
			dmenu->addChild(heart, 100);
			heart->setPosition(OnlineUI::toMenu(dmenu, {off + 0.f, sB + off + 50.f}));
		}
	}
	else if (!(type >= 100 && type <= 102) && type != 9 && type != 10 && type != 14)
	{
		// refresh: bottom-right, shown once a page is in
		auto rmenu = GDMenu::create();
		addChild(rmenu, 2);
		auto spr = Sprite::createWithSpriteFrameName("GJ_updateBtn_001.png");
		_refreshBtn = OnlineUI::item(spr, [this](Node*) { onRefresh(); });
		rmenu->addChild(_refreshBtn);
		_refreshBtn->setVisible(false);
		const float off = spr->getContentSize().width * 0.5f + 4.f;
		rmenu->setPosition({sR - off, sB + off});   // init 0x3e2000: the menu sits on the corner, the button at its origin
	}

	// info: every screen but My Levels / My Lists
	if (!localScreen)
	{
		auto imenu = GDMenu::create();
		addChild(imenu, 2);
		auto info = OnlineUI::item("GJ_infoIcon_001.png", [this](Node*) { onInfo(); });
		info->setSizeMult(2.f);
		imenu->addChild(info);
		imenu->setPosition({sL + 30.f, sB + 30.f});   // init 0x3e2000: the menu sits on the corner, the button at its origin
	}

	// the safe's mode buttons (2.2091 init 0x3e2000): vault / uncompleted / time (tags 0-2), each a FUN_14006c4d0 node
	if (safeScreen)
	{
		safeMode = type >= 32 ? (search->_uncompletedFilter ? 1 : 0) : 2;
		auto smenu = GDMenu::create();
		addChild(smenu, 2);
		smenu->setPosition({sL + 30.f + 0.f, H * 0.5f});
		static const char* const frames[3] = {"threadBtn_vaultOn_001.png", "threadBtn_uncompletedOn_001.png", "threadBtn_timeOn_001.png"};
		static const float ys[3] = {90.f, 55.f, 20.f};
		for (int i = 0; i < 3; i++)
		{
			// FUN_14006c4d0(frame, on, colour): child 1 = the sprite, child 2 = its grey copy; one shows
			auto on = Sprite::createWithSpriteFrameName(frames[i]);
			auto off = CCSpriteGrayscale::createWithSpriteFrameName(frames[i]);
			off->setColor(Color32(150, 150, 150));
			off->setOpacity(215);   // (after the colour: setColor clobbers opacity here)
			CCSpriteGrayscale::setLuminance(off, 0.2415f, 0.828f, 0.0805f);
			auto node = Node::create();
			const Size cs = on->getContentSize();
			node->setContentSize(cs);
			on->setPosition(cs * 0.5f);
			on->setTag(1);
			node->addChild(on);
			off->setPosition(cs * 0.5f);
			off->setTag(2);
			node->addChild(off);
			on->setVisible(safeMode == i);
			off->setVisible(safeMode != i);
			_safeModeNodes[i] = node;
			auto item = OnlineUI::item(node, [this, i](Node*) { onSafeMode(i); });
			item->setSizeMult(1.2f);
			item->setTag(i);
			smenu->addChild(item);
			item->setPosition({0.f, ys[i]});
		}
	}

	auto keys = EventListenerKeyboard::create();
	keys->onKeyPressed = [this](KeyboardEvent* e) {
		if (OnlineUI::isPopupOpen())
			return;
		switch (e->getKeyCode())
		{
		case KeyboardEvent::KeyCode::KEY_ESCAPE: onBack(); break;
		case KeyboardEvent::KeyCode::KEY_LEFT_ARROW: if (_prevBtn->isVisible()) onPrevPage(); break;
		case KeyboardEvent::KeyCode::KEY_RIGHT_ARROW: if (_nextBtn->isVisible()) onNextPage(); break;
		default: break;
		}
	};
	_eventDispatcher->addEventListenerWithSceneGraphPriority(keys, this);

	setupLevelBrowser(nullptr);
	loadPage(_searchObject);
	return true;
}

void LevelBrowserLayer::onEnter()
{
	Layer::onEnter();
	GameLevelManager::getInstance()->_levelManagerDelegate = this;
	// LevelListLayer::onEnter (0x42cee0): back on the list page, its stats again
	if (_levelList && _listExited)
		updateStatsArt();
	// onEnter (:259726-259777): a local list reloads (a level may have been deleted or moved)
	if (_list && (_searchObject->_screenID == kGJSearchTypeSavedLevels || _searchObject->_screenID == kGJSearchTypeFavouriteLevels
		|| _searchObject->_screenID == kGJSearchTypeMyLevels))
		loadPage(_searchObject);
}

void LevelBrowserLayer::onExit()
{
	auto glm = GameLevelManager::getInstance();
	if (glm->_levelManagerDelegate == this)
		glm->_levelManagerDelegate = nullptr;
	Layer::onExit();
	_listExited = true;   // LevelListLayer::onExit (0x42cf10)
}

// loadPage (:257135-257545), online path
void LevelBrowserLayer::loadPage(GJSearchObject* search)
{
	if (search != _searchObject)
	{
		search->retain();
		_searchObject->release();
		_searchObject = search;
	}
	auto glm = GameLevelManager::getInstance();
	glm->_levelManagerDelegate = this;
	const std::string key = _searchObject->getKey();
	// the key at +0x4f8: where EditLevelLayer::onBack 0x17cdf0 returns
	if (auto* last = _searchObject->clone())
	{
		last->retain();
		AX_SAFE_RELEASE(glm->_lastBrowserSearch);
		glm->_lastBrowserSearch = last;
	}

	// local types (loadPage :257237-257516): saved (99) / favourite (100), 10 per page; My Levels (98) = the local
	// created levels, newest first
	const bool myLevels = _searchObject->_screenID == kGJSearchTypeMyLevels;
	if ((int)_searchObject->_screenID == 0x66 || (int)_searchObject->_screenID == 0x67)
	{
		// My Lists: +0x178, the folder when above 0 (+0x170 == folder). Favorite Lists: getSavedLevelLists(folder).
		// The same paging and search as the levels
		const bool savedLists = (int)_searchObject->_screenID == 0x67;
		auto all = savedLists ? glm->getSavedLevelLists(_searchObject->_folder) : LocalLevelManager::sharedState()->localLists();
		if (!savedLists && _searchObject->_folder > 0)
			std::erase_if(all, [this](const auto& l) { return l->folder != _searchObject->_folder; });
		_clearSearchBtn->setVisible(false);
		if (!_searchObject->_searchQuery.empty())
		{
			auto lower = [](std::string s) {
				for (char& c : s) c = (char)std::tolower((unsigned char)c);
				return s;
			};
			const std::string q = lower(_searchObject->_searchQuery);
			std::erase_if(all, [&](const auto& l) { return lower(l->name).find(q) == std::string::npos; });
			_clearSearchBtn->setVisible(true);
		}
		GameLevelManager::StoredResult result;
		const int perPage = GameManager::getInstance()->getGameVariable("0093") ? 20 : 10;
		const int offset = _searchObject->_page * perPage;
		_lastPage = (int)(std::ceil((float)all.size() / (float)perPage) - 1.f);
		for (int i = offset; i < (int)all.size() && i < offset + perPage; i++)
			result.lists.push_back(all[i]);
		result.page = {(int)all.size(), offset, (int)result.lists.size()};
		_loading->setVisible(false);
		setupPageInfo(result.page);
		_countLabel->setVisible(!all.empty());   // (loadPage 0x3e4290: +0x2a0 hidden when the total is 0)
		setupLevelBrowser(&result);
		if (_emptyText) _emptyText->removeFromParent();
		_emptyText = nullptr;
		if (all.empty())
		{
			const Size win = Director::getInstance()->getCanvasSize();
			_emptyText = TextArea::create(savedLists ? "You have not <cg>favorited</c>\nany <cl>lists</c> yet!"
					: "Tap <cg>New</c> to create a <cl>list</c>!",
				"bigFont.fnt", 1.f, 600.f, {0.5f, 1.f}, 40.f);
			_emptyText->setPosition({win.width * 0.5f, win.height * 0.5f + 10.f});
			_emptyText->setScale(0.6f);
			addChild(_emptyText);
		}
		return;
	}
	if (myLevels || _searchObject->_screenID == kGJSearchTypeSavedLevels || _searchObject->_screenID == kGJSearchTypeFavouriteLevels)
	{
		scenetime::Scope _st(fmt::format("local level page (type {})", (int)_searchObject->_screenID));
		if (_clearSearchBtn) _clearSearchBtn->setVisible(false);
		// 98: the levels of the folder when it is above 0 (+0x3dc == folder). 99 / 100: getSavedLevels(.., folder)
		auto all = myLevels ? LocalLevelManager::sharedState()->localLevels()
		                    : glm->getSavedLevelsVector(_searchObject->_screenID == kGJSearchTypeFavouriteLevels, _searchObject->_folder);
		if (myLevels && _searchObject->_folder > 0)
			std::erase_if(all, [this](GJGameLevel* l) { return l->_folder != _searchObject->_folder; });
		GameLevelManager::StoredResult result;
		// a search: getItemsMatchingSearch 0x3e91c0 = the lower-case name contains the lower-case text
		if (!_searchObject->_searchQuery.empty())
		{
			auto lower = [](std::string s) {
				for (char& c : s) c = (char)std::tolower((unsigned char)c);
				return s;
			};
			const std::string q = lower(_searchObject->_searchQuery);
			std::erase_if(all, [&](GJGameLevel* l) { return lower(l->_levelName).find(q) == std::string::npos; });
			if (_clearSearchBtn) _clearSearchBtn->setVisible(true);
		}
		const int perPage = GameManager::getInstance()->getGameVariable("0093") ? 20 : 10;
		const int offset = _searchObject->_page * perPage;
		_lastPage = (int)(std::ceil((float)all.size() / (float)perPage) - 1.f);
		for (int i = offset; i < (int)all.size() && i < offset + perPage; i++)
			result.levels.push_back(all[i]);
		result.page = {(int)all.size(), offset, (int)result.levels.size()};
		_loading->setVisible(false);
		// loadLevelsFinished 0x3e6010: every level of the page unticked, a check box when there is a strip
		_pageLevels = result.levels;
		for (GJGameLevel* l : _pageLevels)
		{
			l->_selected = false;
			l->_selectable = _strip != nullptr;
		}
		updateSelection();
		setupPageInfo(result.page);
		_countLabel->setVisible(!all.empty());   // (loadPage 0x3e4290: +0x2a0 hidden when the total is 0)
		setupLevelBrowser(&result);
		if (_emptyText) _emptyText->removeFromParent();
		_emptyText = nullptr;
		if (all.empty())
		{
			const Size win = Director::getInstance()->getCanvasSize();
			// empty-state texts: 99 (:257237 branch), 100 and 98 (the 0x62 branch: "Tap New to create a level")
			_emptyText = TextArea::create(myLevels
					? "Tap <cg>New</c> to create a <cl>level</c>!"
					: _searchObject->_screenID == kGJSearchTypeSavedLevels
					? "You have not <cg>downloaded</c> any <cl>levels</c> yet!"
					: "Levels marked as <cg>Favorite</c> will show up here!",
				"bigFont.fnt", 1.f, 600.f, {0.5f, 1.f}, 40.f);
			_emptyText->setPosition({win.width * 0.5f, win.height * 0.5f + 10.f});
			_emptyText->setScale(0.6f);
			addChild(_emptyText);
		}
		return;
	}
	_loading->setVisible(true);
	if (_refreshBtn)
		_refreshBtn->setVisible(false);
	// (the list page, +0x2fc, has no page arrows)
	if (!_listPage)
	{
		_prevBtn->setVisible(false);
		auto next = _searchObject->clone();
		next->_page++;
		_nextBtn->setVisible(glm->getStoredOnlineLevels(next->getKey()) != nullptr);
	}

	if (auto stored = glm->getStoredOnlineLevels(key))
	{
		setupPageInfo(stored->page);
		loadLevelsFinished(*stored, key);
	}
	else
	{
		if (!_cached)
			setupLevelBrowser(nullptr);
		glm->getOnlineLevels(_searchObject);
		if (_countLabel)
			_countLabel->setString(" ");
	}
	if (_pageBtn)
		_pageBtn->setVisible(_nextBtn->isVisible() || _prevBtn->isVisible());
}

void LevelBrowserLayer::setupLevelBrowser(const GameLevelManager::StoredResult* result)
{
#ifdef OD_GEODE_HOST
	_setupResult = result;
	auto array = cocos2d::CCArray::create();
	if (result && result->lists.empty() && result->packs.empty())
	{
		for (GJGameLevel* level : result->levels)
			array->addObject(level);
		for (auto& user : result->users)
			array->addObject(user.get());
	}
	setupLevelBrowserGD(result && result->lists.empty() && result->packs.empty() ? array : nullptr);
	array->removeAllObjects();
#else
	setupLevelBrowserImpl(result);
#endif
}

// 0x3e5440
void LevelBrowserLayer::setupLevelBrowserGD(ax::Object*)
{
	setupLevelBrowserImpl(_setupResult);
}

// setupLevelBrowser (:256374-256506); row height per cell type (CustomListView::getCellHeight, PC 0xab500)
void LevelBrowserLayer::setupLevelBrowserImpl(const GameLevelManager::StoredResult* result)
{
	if (_list)
		_list->removeFromParent();
	const Size win = Director::getInstance()->getCanvasSize();
	const float listH = _listHeight > 0 ? (float)_listHeight : 220.f;

	auto list = ui::ListView::create();
	list->setDirection(ui::ScrollView::Direction::VERTICAL);
	list->setBounceEnabled(true);
	list->setScrollBarEnabled(false);
	list->setClippingEnabled(true);
	list->setClippingType(ui::Layout::ClippingType::SCISSOR);
	list->setContentSize({356.f, listH});
	list->setAnchorPoint({0.f, 0.f});
	list->setPosition({0.f, 0.f});
	// (types 25 / 26: the items are updateResultArray's, which the list page has without a result too)
	if (result || _levelList)
	{
		int row = 0;
		float cellH = 90.f;
		if (_searchObject->_screenID == kGJSearchTypeUsers)
		{
			cellH = 60.f;
			for (const auto& u : result->users)
				list->pushBackCustomItem(OnlineCells::createUserCell(*u, 356.f, cellH, row++));
		}
		else if (_searchObject->_screenID == kGJSearchTypeMapPack)
		{
			// map pack rows: CustomListView::getCellHeight case 0xe (2.2081 0xab500) = 100
			cellH = 100.f;
			for (const auto& p : result->packs)
				list->pushBackCustomItem(MapPackCell::create(p, 356.f, cellH, row++));
		}
		else if (_searchObject->_searchMode == 1 || (int)_searchObject->_screenID == 0x67)
		{
			for (const auto& l : result->lists)
				list->pushBackCustomItem(OnlineCells::createListCell(l, 356.f, cellH, row++));
		}
		else
		{
			// My Levels (98) is list type 5 (setupLevelBrowser 2.2091 0x3e5440): 70 high rows
			if (_searchObject->_screenID == kGJSearchTypeMyLevels) cellH = 70.f;
			// the list page (types 25 / 26) is list type 26 / 29: compact 50 high rows numbered by list position
			if (_levelList) cellH = 50.f;
			for (GJGameLevel* l : _levelList ? listLevels(result) : result->levels)
			{
				auto cell = _levelList ? LevelCell::createCompact(l, 356.f, row + 1) : LevelCell::create(l, 356.f, cellH);
				cell->updateBGColor(row++);
				cell->_cellAction = [this](LevelCell* c, int action) { cellPerformedAction(c, action); };
				// (a TableViewCell is no ui::Widget: the list item holds it)
				auto item = ax::ui::Widget::create();
				item->setContentSize(cell->getContentSize());
				item->addChild(cell);
				list->pushBackCustomItem(item);
			}
		}
		// BoomListView::init: lockList when the rows don't fill the view
		if (row * cellH <= listH)
			list->setBounceEnabled(false);
		else
		{
			// GD 2.2091: an overflowing list starts 1 lower and stops 2 short of the end
			list->setTopPadding(1.f);
			list->setBottomPadding(2.f);
		}
	}

	_listView = list;
	const int type = (int)_searchObject->_screenID;
	_list = (type == 25 || type == 26 ? createListFrameLayer : createListLayer)(
		list, getSearchTitle(_searchObject), {191, 114, 62, 255}, 356.f, listH);
	addChild(_list);
	_list->setPosition({(win.width - 356.f) / 2, (win.height - listH) / 2 - 10.f + 5.f + _listYOffset});
	// 2.2091 0x3e558d: CustomListView::create(..., +0x308) - a reload from FUN_1403eb550 keeps the scroll position
	if (result && _restoreScroll)
	{
		list->doLayout();
		list->setInnerContainerPosition({list->getInnerContainerPosition().x, _restoreScrollY});
	}
}

// LevelBrowserLayer::onGoToPage (0x3e64d0): the popup reports to setIDPopupClosed
void LevelBrowserLayer::onGoToPage(ax::Object*)
{
	if (!_searchObject)
		return;
	auto popup = SetIDPopup::create(_searchObject->_page + 1, 1, 1000, "Go to Page", "Go", true, 1, 60.f, nullptr);
	popup->setTag(3);
	popup->m_delegate = this;
	popup->show();
}

// LevelBrowserLayer::setIDPopupClosed (0x3e66b0): tag 4 = the folder, any other = the page
void LevelBrowserLayer::setIDPopupClosed(SetIDPopup* popup, int value)
{
	if (popup && popup->getTag() == 4)
		goToFolder(value);
	else
		goToPage(value);
}

// the page branch of setIDPopupClosed: the 1-based page, at most m_lastPage (+0x2e8) when that is known
void LevelBrowserLayer::goToPage(int value)
{
	int idx = value - 1;
	if (_lastPage > 0 && _lastPage < idx) idx = _lastPage;
	if (_searchObject && idx != _searchObject->_page)
	{
		auto page = _searchObject->clone();
		page->_page = idx;
		loadPage(page);
	}
}

// the folder branch of setIDPopupClosed (tag 4): folder 0..999 in gv 0091 (0092 for saved levels)
void LevelBrowserLayer::goToFolder(int value)
{
	if (!_searchObject)
		return;
	const int folder = std::clamp(value, 0, 999);
	auto page = _searchObject->clone();
	page->_folder = folder;
	page->_page = 0;
	const bool saved = page->_screenID == kGJSearchTypeSavedLevels;
	loadPage(page);
	GameManager::getInstance()->setIntGameVariable(saved ? "0092" : "0091", folder);
}

// LevelBrowserLayer::onGoToFolder 0x3e65f0
void LevelBrowserLayer::onGoToFolder()
{
	showSetFolderPopup(_searchObject->_folder, _searchObject->_screenID == kGJSearchTypeMyLevels, "Go to Folder",
	                   [this](int value) { goToFolder(value); });
}

// LevelListLayer::init / updateStatsArt: diffIcon_%02d_btn_001 (6, 7 -> 7, 8; 8 -> 6; above 10 or below 0 -> 0),
// diffIcon_auto_btn_001 for 0
static std::string listFaceFrame(int difficulty)
{
	unsigned d = (unsigned)difficulty;
	if (d == 0)
		return "diffIcon_auto_btn_001.png";
	if (d > 10)
		d = 0;
	else if (d == 6 || d == 7)
		d++;
	else if (d == 8)
		d = 6;
	return fmt::format("diffIcon_{:02}_btn_001.png", d);
}

// LevelListLayer::init (0x42b2b0)
bool LevelBrowserLayer::initList()
{
	if (!ax::Layer::init())
		return false;
	auto list = _levelList;
	const bool editMode = list->listType == 2;
	GJSearchObject* search = nullptr;
	if (editMode)
	{
		// a created list: type 26 on its levels string, a 200 high table 9 lower
		_listHeight = 200;
		_listYOffset = -9.f;
		std::string ids;
		for (int id : list->levels)
			ids += (ids.empty() ? "" : ",") + std::to_string(id);
		search = GJSearchObject::create((SearchType)26, ids);
	}
	else
		search = GJSearchObject::create((SearchType)25, std::to_string(list->listID));
	_searchObject = search;
	_searchObject->retain();

	const Size win = Director::getInstance()->getCanvasSize();
	const float W = win.width, H = win.height;
	const float sL = OnlineUI::screenLeft(), sR = OnlineUI::screenRight(), sT = OnlineUI::screenTop();
	const std::string bigFont = GameToolbox::getTextureString("bigFont.fnt");
	const std::string goldFont = GameToolbox::getTextureString("goldFont.fnt");

	_background = OnlineUI::addBackground(this, -2);

	// m_buttonMenu: the back button, then the page's other buttons
	auto backBtn = OnlineUI::item("GJ_arrow_01_001.png", [this](Node*) { onBack(); });
	backBtn->setSizeMult(1.6f);
	auto menu = GDMenu::create();
	menu->addChild(backBtn);
	addChild(menu, 1);
	menu->setPosition({sL + 24.f, sT - 23.f});
	_listMenu = menu;

	_listDiffSprite = Sprite::createWithSpriteFrameName(listFaceFrame(list->difficulty));
	_listFeatureSprite = Sprite::createWithSpriteFrameName("GJ_featuredCoin_001.png");
	if (editMode)
	{
		// the name box: square02b_001 (rect 80) 365 x 40, (0, 56, 141), z -1
		const Vec2 namePos{W * 0.5f, sT - 30.f};
		auto nameBg = ui::Scale9Sprite::create(GameToolbox::getTextureString("square02b_001.png"), Rect(0, 0, 80, 80));
		nameBg->setOpacity(255);
		nameBg->setContentSize({365.f, 40.f});
		addChild(nameBg, -1);
		nameBg->setPosition(namePos);
		nameBg->setColor({0, 56, 141});
		if (list->version > 1 || list->uploaded)
		{
			auto name = Label::createWithBMFont(goldFont, list->name);
			addChild(name, 20);
			name->setPosition(namePos);
		}
		else
		{
			auto input = GDTextInput::create(300.f, 50.f, "List Name", "bigFont.fnt");
			addChild(input, 18);
			input->setTag(1002);
			input->setPosition(namePos);
			input->setCharLimit(25);
			if (!list->name.empty())
				input->setString(list->name);
			input->setLabelPlaceholderColor({120, 170, 240, 255});
			input->setLabelPlaceholderScale(0.7f);
			// textChanged (0x430eb0): the text is the list's name
			input->onTextChanged = [list](GDTextInput* in) { list->name = in->getString(); };
		}
	}
	else
	{
		// the name, the creator 10 right of it and the face 10 left of it, centred together
		auto name = Label::createWithBMFont(bigFont, list->name);
		addChild(name, 20);
		name->setPosition({W * 0.5f, sT - 20.f});
		GameToolbox::limitLabelWidth(name, 240.f, 0.8f, 0.f);
		auto creator = Label::createWithBMFont(goldFont, list->userName);
		GameToolbox::limitLabelWidth(creator, 90.f, 0.8f, 0.f);
		const float nameW = name->getContentSize().width * name->getScale();
		const float creatorW = creator->getContentSize().width * creator->getScale();
		const int accountID = list->accountID;
		auto creatorBtn = OnlineUI::item(creator, [accountID](Node*) {
			if (accountID > 0) ProfilePage::create(accountID, false)->show();   // onViewProfile 0x42f540
		});
		menu->addChild(creatorBtn);
		creatorBtn->setPosition(OnlineUI::toMenu(menu, name->getPosition() + Vec2(nameW * 0.5f + creatorW * 0.5f + 10.f, 0.f)));
		_listDiffSprite->setScale(0.8f);
		_listFeatureSprite->setScale(0.8f);
		const float faceW = _listDiffSprite->getContentSize().width * _listDiffSprite->getScale();
		const float dx = -((nameW + creatorW + 10.f - faceW - 10.f) - nameW) * 0.5f;
		name->setPosition(name->getPosition() + Vec2(dx, 0.f));
		creatorBtn->setPosition(creatorBtn->getPosition() + Vec2(dx, 0.f));
		addChild(_listDiffSprite, 2);
		addChild(_listFeatureSprite, 1);
		_listDiffSprite->setPosition(name->getPosition() + Vec2(-nameW * 0.5f - faceW * 0.5f - 10.f, -1.f));
		_listFeatureSprite->setPosition(_listDiffSprite->getPosition() + Vec2(0.f, _listDiffSprite->getScale() * -6.f));
	}
	_listPage = true;

	// the right-hand column, 41 apart from 25 inside the top-right corner
	Vec2 c = OnlineUI::toMenu(menu, {sR - 25.f - 0.f, sT - 25.f});
	auto side = [&](Sprite* spr, std::function<void(Node*)> cb, int z = 0) {
		auto item = OnlineUI::item(spr, cb);
		menu->addChild(item, z);
		item->setPosition(c);
		c += Vec2(0.f, -41.f);
		return item;
	};
	auto frame = [](const char* name, float scale) {
		auto spr = Sprite::createWithSpriteFrameName(name);
		spr->setScale(scale);
		return spr;
	};
	if (editMode)
	{
		side(frame("GJ_deleteBtn_001.png", 0.8f), nullptr);   // confirmDelete 0x430340
		auto updateSpr = frame("GJ_updateBtn_001.png", 0.8f);
		_refreshBtn = side(updateSpr, [this](Node*) { onRefresh(); });
		side(frame("GJ_chatBtn_001.png", 0.8f), nullptr);       // onDescription 0x42f6b0
		side(frame("GJ_editModeBtn_001.png", 0.8f), nullptr);   // 0x42ff70: the cells' edit mode
		// the face and coin on a plain button (onSelectIcon 0x42fb70)
		auto plain = Sprite::createWithSpriteFrameName("GJ_plainBtn_001.png");
		plain->addChild(_listDiffSprite, 3);
		plain->addChild(_listFeatureSprite, 2);
		_listDiffSprite->setPosition({plain->getContentSize().width * 0.5f, plain->getContentSize().height * 0.5f});
		_listFeatureSprite->setPosition(_listDiffSprite->getPosition());
		plain->setScale(0.8f);
		side(plain, nullptr);
		side(frame("GJ_duplicateBtn_001.png", 0.8f), [](Node*) {
			AlertLayer::create("Clone List", "Create a <cl>copy</c> of this <cl>list</c>?", "NO", "YES", 300.f, nullptr, nullptr)->show();
		});
		// share (onShare 0x42fcf0), as wide as the refresh button
		auto share = Sprite::createWithSpriteFrameName("GJ_shareBtn_001.png");
		share->setScale(updateSpr->getContentSize().width * updateSpr->getScale() / share->getContentSize().width);
		side(share, nullptr);
	}
	else
	{
		// (GD's refresh is onRefreshLevelList 0x42e4e0)
		_refreshBtn = side(frame("GJ_updateBtn_001.png", 0.8f), [this](Node*) { onRefresh(); });
		// onInfo 0x42f8d0: the list's comments
		side(frame("GJ_infoBtn_001.png", 0.8f), [list](Node*) { InfoLayer::create(nullptr, nullptr, list)->show(); });
		// onLike 0x42f910 -> likedItem 0x42fa00
		_likeBtn = side(frame("GJ_like2Btn_001.png", 0.8f), [this, list](Node*) {
			LikeItemLayer::create(4, list->listID, 0, [this, list](bool like) {
				updateListSideButtons();
				list->likes += like ? 1 : -1;
				updateStatsArt();
			})->show();
		});
		side(frame("GJ_duplicateBtn_001.png", 0.8f), [](Node*) {
			AlertLayer::create("Clone List", "Create a <cl>copy</c> of this <cl>list</c>?", "NO", "YES", 300.f, nullptr, nullptr)->show();
		});
		// LevelListLayer::onFavorite (0x42f580): saves the list, or takes it out of the saved lists
		auto heart = side(Sprite::createWithSpriteFrameName(list->favourite ? "gj_heartOn_001.png" : "gj_heartOff_001.png"), nullptr, 100);
		heart->setSizeMult(1.1f);
		heart->setCallback([list, heart](Node*) {
			const bool was = list->favourite;
			list->favourite = !was;
			heart->setSpriteFrame(was ? "gj_heartOff_001.png" : "gj_heartOn_001.png");
			if (was)
				GameLevelManager::getInstance()->deleteLevelList(list);
			else
				GameLevelManager::getInstance()->saveLevelList(list);
		});
		// the player's own list: remove it from the server (0x430470)
		if (list->accountID == GJAccountManager::sharedState()->getAccountID())
			side(frame("GJ_deleteServerBtn_001.png", 0.8f), nullptr);
	}

	// GJLevelList::showListInfo (0x42ced0), at (30, 30)
	auto info = OnlineUI::item("GJ_infoIcon_001.png", [list](Node*) { OnlineCells::showListInfo(*list); });
	info->setSizeMult(1.2f);
	menu->addChild(info);
	info->setPosition(OnlineUI::toMenu(menu, {30.f, 30.f}));

	_loading = LoadingCircle::create();
	_loading->m_parentLayer = this;
	_loading->show();
	_loading->setVisible(false);

	auto noInternet = TextArea::create("No <cg>Internet</c> connection!", "bigFont.fnt", 1.f, 600.f, {0.5f, 1.f}, 20.f);
	noInternet->setPosition({W * 0.5f, H * 0.5f + 10.f});
	noInternet->setScale(0.6f);
	addChild(noInternet, 2);
	noInternet->setVisible(false);
	_noInternet = noInternet;

	auto keys = EventListenerKeyboard::create();
	keys->onKeyPressed = [this](KeyboardEvent* e) {
		if (!OnlineUI::isPopupOpen() && e->getKeyCode() == KeyboardEvent::KeyCode::KEY_ESCAPE)
			onBack();
	};
	_eventDispatcher->addEventListenerWithSceneGraphPriority(keys, this);

	updateListSideButtons();
	updateStatsArt();
	if (editMode)
	{
		_cached = true;
		setupLevelBrowser(nullptr);
	}
	else
		loadPage(_searchObject);
	return true;
}

// LevelListLayer::updateSideButtons (0x42fa60): a voted list's like button is off, GJ_like2Btn2_001
void LevelBrowserLayer::updateListSideButtons()
{
	if (!_likeBtn || !GameLevelManager::getInstance()->hasLikedItem(4, _levelList->listID, 0))
		return;
	_likeBtn->setEnabled(false);
	_likeBtn->setSpriteFrame("GJ_like2Btn2_001.png");
}

// LevelListLayer::updateStatsArt (0x42cf30): the face, the progress bar and (online lists) the stats column, rebuilt
void LevelBrowserLayer::updateStatsArt()
{
	_listExited = false;
	for (Node* n : _statsNodes)
		n->removeFromParent();
	_statsNodes.clear();
	auto list = _levelList;
	_listDiffSprite->setSpriteFrame(listFaceFrame(list->difficulty));
	_listFeatureSprite->setVisible(list->featured);

	const Size win = Director::getInstance()->getCanvasSize();
	const std::string bigFont = GameToolbox::getTextureString("bigFont.fnt");
	const int completed = OnlineCells::completedLevels(*list);
	const int levels = (int)list->levels.size();
	int total = levels;
	const bool hasReward = list->reward > 0 && list->rewardCount > 0;
	const bool claimed = false;   // GameStatsManager::hasClaimedListReward
	if (hasReward && !claimed)
		total = list->rewardCount;
	auto add = [this](Node* n, int z) {
		addChild(n, z);
		_statsNodes.push_back(n);
	};

	auto track = Sprite::create(GameToolbox::getTextureString("GJ_progressBar_001.png"));
	track->setColor({0, 0, 0});
	track->setOpacity(125);
	track->setScaleY(0.8f);
	track->setScaleX(0.8f);
	add(track, 3);
	track->setPosition({win.width * 0.5f, 16.f});
	auto fill = Sprite::create(GameToolbox::getTextureString("GJ_progressBar_001.png"));
	fill->setScaleX(0.98f);
	fill->setScaleY(0.76f);
	fill->setColor((!hasReward || claimed) ? Color32(80, 190, 255) : Color32(255, 84, 50));
	fill->setOpacity(225);
	const float fw = fill->getTextureRect().size.width, fh = fill->getTextureRect().size.height;
	track->addChild(fill, 1);
	fill->setAnchorPoint({0.f, 0.5f});
	fill->setPosition({(fw - fw * 0.98f) * 0.5f, track->getContentSize().height * 0.5f});
	const float frac = total > 0 ? (float)completed / (float)total : 0.f;
	fill->setTextureRect(Rect(0.f, 0.f, std::min(fw, fw * frac), fh));
	auto count = Label::createWithBMFont(bigFont, fmt::format("{}/{}", completed, total));
	add(count, 4);
	count->setPosition(track->getPosition() + Vec2(0.f, 1.f));
	count->setScale(0.5f);
	if (list->listType == 2)
		return;

	// downloads, likes, then the reward, down the left side
	const float step = (hasReward && !claimed) ? 45.f : 52.f;
	auto dlIcon = Sprite::createWithSpriteFrameName("GJ_downloadsIcon_001.png");
	dlIcon->setScale(0.8f);
	dlIcon->setPosition({26.f, win.height * 0.5f + 88.f});
	add(dlIcon, 1);
	auto dl = Label::createWithBMFont(bigFont, LevelCell::intToShortString(list->downloads));
	dl->setScale(0.4f);
	dl->setPosition(dlIcon->getPosition() + Vec2(0.f, -21.f));
	add(dl, 1);
	auto likeIcon = Sprite::createWithSpriteFrameName(list->likes >= 0 ? "GJ_likesIcon_001.png" : "GJ_dislikesIcon_001.png");
	likeIcon->setScale(0.8f);
	likeIcon->setPosition(dlIcon->getPosition() + Vec2(0.f, (list->likes < 0 ? 4.f : 0.f) - step));
	add(likeIcon, 1);
	auto likes = Label::createWithBMFont(bigFont, LevelCell::intToShortString(list->likes));
	likes->setScale(0.4f);
	likes->setPosition(likeIcon->getPosition() + Vec2(0.f, -21.f));
	add(likes, 1);
	if (!hasReward)
		return;
	if (claimed)
	{
		auto diamonds = Sprite::createWithSpriteFrameName("GJ_diamondsIcon_001.png");
		add(diamonds, 0);
		diamonds->setPosition(likeIcon->getPosition() + Vec2(0.f, -step));
		diamonds->setScale(0.9f);
		auto amount = Label::createWithBMFont(bigFont, LevelCell::intToShortString(list->reward));
		amount->setScale(0.4f);
		amount->setPosition(diamonds->getPosition() + Vec2(0.f, -21.f));
		add(amount, 1);
		return;
	}
	auto diamond = Sprite::createWithSpriteFrameName("diamond_small01_001.png");
	add(diamond, 10);
	diamond->setPosition(track->getPosition() + Vec2(125.f, 0.f));
	auto completes = Sprite::createWithSpriteFrameName("GJ_completesIcon_001.png");
	add(completes, 0);
	completes->setPosition(likeIcon->getPosition() + Vec2(0.f, -step));
	completes->setScale(0.8f);
	auto done = Label::createWithBMFont(bigFont, fmt::format("{}/{}", completed, levels));
	add(done, 0);
	done->setPosition(completes->getPosition() + Vec2(0.f, -21.f));
	done->setScale(0.4f);
	// the reward button (onClaimReward 0x42df10): a 50 x 50 node, the chest (grey until enough levels are beaten)
	// on a zero-size node at its centre, the diamonds under it
	auto node = Node::create();
	node->setContentSize({50.f, 50.f});
	auto inner = Node::create();
	inner->setContentSize(Size::zero);
	node->addChild(inner);
	inner->setPosition({node->getContentSize().width * 0.5f, node->getContentSize().height * 0.5f});
	Sprite* chest = nullptr;
	if (completed < list->rewardCount)
	{
		chest = CCSpriteGrayscale::createWithSpriteFrameName("GJ_rewardBtn_001.png");
		CCSpriteGrayscale::setLuminance(chest, 0.33f, 0.33f, 0.33f);
		chest->setColor(Color32(175, 175, 175));
	}
	else
		chest = Sprite::createWithSpriteFrameName("GJ_rewardBtn_001.png");
	chest->setScale(0.6f);
	inner->addChild(chest);
	auto rewardBtn = OnlineUI::item(node, nullptr);
	_listMenu->addChild(rewardBtn);
	rewardBtn->setPosition(OnlineUI::toMenu(_listMenu, completes->getPosition() + Vec2(0.f, -54.f)));
	auto rewardDiamond = Sprite::createWithSpriteFrameName("diamond_small01_001.png");
	inner->addChild(rewardDiamond);
	rewardDiamond->setPosition(chest->getPosition() + Vec2(8.f, -25.f));
	auto rewardLabel = Label::createWithBMFont(bigFont, std::to_string(list->reward));
	inner->addChild(rewardLabel);
	rewardLabel->setAnchorPoint({1.f, 0.5f});
	rewardLabel->setPosition(rewardDiamond->getPosition() + Vec2(-8.f, 0.f));
	rewardLabel->setScale(0.4f);
	_statsNodes.push_back(rewardBtn);
}

std::vector<GJGameLevel*> LevelBrowserLayer::listLevels(const GameLevelManager::StoredResult* result)
{
	std::vector<GJGameLevel*> out;
	auto glm = GameLevelManager::getInstance();
	for (int id : _levelList->levels)
	{
		GJGameLevel* level = glm->getSavedLevel(id);
		if (!level && result)
		{
			auto it = std::find_if(result->levels.begin(), result->levels.end(), [id](GJGameLevel* l) { return l->_levelID == id; });
			if (it != result->levels.end())
				level = *it;
		}
		if (!level)
		{
			// 0x272e00: a new GJGameLevel with only the id, named by it
			auto it = std::find_if(_placeholderLevels.begin(), _placeholderLevels.end(),
				[id](const std::unique_ptr<GJGameLevel>& l) { return l->_levelID == id; });
			if (it == _placeholderLevels.end())
			{
				auto placeholder = std::unique_ptr<GJGameLevel>(GJGameLevel::create());
				placeholder->_levelID = id;
				placeholder->_levelName = std::to_string(id);
				it = _placeholderLevels.insert(_placeholderLevels.end(), std::move(placeholder));
			}
			level = it->get();
		}
		out.push_back(level);
	}
	return out;
}

// setupPageInfo (:256735-256817) + updateLevelsLabel (:256701-256719)
void LevelBrowserLayer::setupPageInfo(const GameLevelManager::PageInfo& info)
{
	_total = info.total;
	_offset = info.offset;
	_count = info.count;
	if (_listPage)
		return;
	_prevBtn->setVisible(_offset != 0);
	_nextBtn->setVisible(_offset + _count < _total);
	const int to = std::min(_offset + _count, _total);
	_countLabel->setString(fmt::format("{} to {} of {}", _offset + 1, to, _total));
	GameToolbox::limitLabelWidth(_countLabel, 100.f, 0.6f, 0.f);
	updatePageLabel();
	_pageBtn->setVisible(_nextBtn->isVisible() || _prevBtn->isVisible());
}

// updatePageLabel (:256632-256685)
void LevelBrowserLayer::updatePageLabel()
{
	if (!_pageLabel)
		return;
	_pageLabel->setString(fmt::format("{}", _searchObject->_page + 1));
	GameToolbox::limitLabelWidth(_pageLabel, 32.f, 0.8f, 0.f);
	if (_folderLabel)
	{
		_folderLabel->setString(fmt::format("{}", _searchObject->_folder));
		GameToolbox::limitLabelWidth(_folderLabel, 24.f, 0.55f, 0.f);
	}
	if (_lastPageBtn) _lastPageBtn->setVisible(_lastPage > 0);
}

// loadLevelsFinished (:256522-256593)
void LevelBrowserLayer::loadLevelsFinished(const GameLevelManager::StoredResult& result, const std::string& key)
{
	if (key != _searchObject->getKey())
		return;
	setupPageInfo(result.page);
	setupLevelBrowser(&result);
	_loading->setVisible(false);
	_noInternet->setVisible(false);
	if (_refreshBtn)
		_refreshBtn->setVisible(true);
}

// loadLevelsFailed (:256083-256101)
void LevelBrowserLayer::loadLevelsFailed(const std::string& key)
{
	if (key != _searchObject->getKey())
		return;
	_loading->setVisible(false);
	if (_refreshBtn)
		_refreshBtn->setVisible(true);
	if (_countLabel)
		_countLabel->setString(" ");
}

void LevelBrowserLayer::onNextPage()
{
	auto next = _searchObject->clone();
	next->_page++;
	loadPage(next);
}

void LevelBrowserLayer::onPrevPage()
{
	auto prev = _searchObject->clone();
	prev->_page = std::max(0, prev->_page - 1);
	loadPage(prev);
}

// onRefresh (:259043-259065)
void LevelBrowserLayer::onRefresh()
{
	GameLevelManager::getInstance()->resetTimerForKey(_searchObject->getKey());
	loadPage(_searchObject);
	if (_refreshBtn)
		_refreshBtn->setVisible(false);
}

void LevelBrowserLayer::onInfo()
{
	auto s = _searchObject;
	// 2.2091 onInfo 0x3e6da0, cases 0x15-0x17 / 0x20-0x22: FLAlertLayer "The Safe", "OK", width 380
	if (isSafeType((int)s->_screenID))
	{
		AlertLayer::create("The Safe",
			"Every past <cl>Daily</c>, <cg>Weekly</c>, and <cp>Event</c> level.\n"
			"<cy>Safe:</c> Unlock a past level with <cj>Demon Keys</c> and play it as it originally appeared. Dailies give "
			"<cy>Stars</c> only, with no diamonds or orbs. <cg>Weekly</c> and <cp>Event</c> levels still give their "
			"<cg>chest</c> rewards.\n"
			"<cy>Check:</c> Show only levels you have not beaten.\n"
			"<cy>Clock:</c> Play levels as normal online levels.",
			"OK", 380.f, nullptr)->show();
		return;
	}
	AlertLayer::create("Search Info", fmt::format("Type: {}\nQuery: {}\nDifficulty: {}\nLength: {}\nPage: {}", (int)s->_screenID,
		s->_searchQuery.empty() ? "-" : s->_searchQuery, s->_difficulty, s->_length, s->_page + 1), 300.f)->show();
}

void LevelBrowserLayer::onBack()
{
	auto dir = Director::getInstance();
	// LevelListLayer::onBack 0x42ef00: a created list goes back to the browser it came from
	if (_levelList && _levelList->listType == 2)
	{
		LocalLevelManager::sharedState()->save();
		dir->replaceScene(TransitionFade::create(0.5f, CreatorDestinations::myLevels()));
		return;
	}
	// GameManager::safePopScene 0x287680: the menu when nothing is underneath
	if (AltDirector::getInstance()->getScenesStack().size() <= 1)
	{
		dir->replaceScene(TransitionFade::create(0.5f, MenuLayer::scene()));
		return;
	}
	GameToolbox::popSceneWithTransition(0.5f);
}

// onNew 0x3e7d60: GameLevelManager::createNewLevel, then the new level's EditLevelLayer
void LevelBrowserLayer::onNew()
{
	if ((int)_searchObject->_screenID == 0x66)
	{
		auto list = GameLevelManager::getInstance()->createNewLocalList();
		GameLevelManager::getInstance()->_newLevelBack = true;   // +0x540
		LocalLevelManager::sharedState()->save();
		Director::getInstance()->replaceScene(TransitionFade::create(0.5f, LevelListLayer::scene(list)));
		return;
	}
	GJGameLevel* level = GameLevelManager::getInstance()->createNewLevel();
	GameLevelManager::getInstance()->_newLevelBack = true;   // +0x540
	LocalLevelManager::sharedState()->save();
	Director::getInstance()->replaceScene(TransitionFade::create(0.5f, EditLevelLayer::scene(level)));
}

void LevelBrowserLayer::onGoToLastPage()
{
	auto page = _searchObject->clone();
	page->_page = _lastPage;
	loadPage(page);
}

// setTextPopupClosed 0x3e9100: the text is the search, page 0
void LevelBrowserLayer::onSearch()
{
	showSetTextPopup("", "Search", 20, "Find Level", "OK", true, 60.f, false, 1, 0, nullptr, [this](const std::string& text) {
		auto page = _searchObject->clone();
		page->_searchQuery = text;
		page->_page = 0;
		loadPage(page);
	});
}

void LevelBrowserLayer::onClearSearch()
{
	auto page = _searchObject->clone();
	page->_searchQuery.clear();
	page->_page = 0;
	loadPage(page);
}

// 0x3e8420: search type 5 on the player's user id (My Lists: the account's user id, lists mode)
void LevelBrowserLayer::onMyOnlineLevels()
{
	auto am = GJAccountManager::sharedState();
	auto search = GJSearchObject::create(kGJSearchTypeUsersLevels, std::to_string(am->getUserID()));
	if ((int)_searchObject->_screenID == 0x66) search->_searchMode = 1;
	Director::getInstance()->replaceScene(TransitionFade::create(0.5f, LevelBrowserLayer::scene(search)));
}

// onLocalMode 0x3e8220: GameManager +0x510 remembers the mode for CreatorLayer::onMyLevels 0x136aa0
void LevelBrowserLayer::onLocalMode()
{
	const bool toLists = _searchObject->_screenID == kGJSearchTypeMyLevels;
	const int mode = toLists ? 0x66 : 0x62;
	GameManager::getInstance()->_localMode = mode;
	auto search = GJSearchObject::create((SearchType)mode);
	if (toLists) search->_searchMode = 1;
	Director::getInstance()->replaceScene(TransitionFade::create(0.5f, LevelBrowserLayer::scene(search)));
}

// the saved levels a delete-all / remove-all applies to: getSavedLevels(favorites, folder), narrowed by the search text
// as getItemsMatchingSearch (0x3e91c0) does
std::vector<GJGameLevel*> LevelBrowserLayer::savedLevelsMatchingSearch(bool favorites) const
{
	auto all = GameLevelManager::getInstance()->getSavedLevelsVector(favorites, _searchObject ? _searchObject->_folder : 0);
	if (_searchObject && !_searchObject->_searchQuery.empty())
	{
		auto lower = [](std::string s) {
			for (char& c : s) c = (char)std::tolower((unsigned char)c);
			return s;
		};
		const std::string q = lower(_searchObject->_searchQuery);
		std::erase_if(all, [&](GJGameLevel* l) { return lower(l->_levelName).find(q) == std::string::npos; });
	}
	return all;
}

// LevelBrowserLayer::onDeleteAll -> FLAlert_Clicked tag 1 (0x3ea2a0): every saved level but the favorites, then Saved
void LevelBrowserLayer::onDeleteAll()
{
	auto alert = AlertLayer::create("Delete All",
		"Delete all saved online levels?\n<cg>Search and folder filters apply.</c>\n<cl>Favorite levels will not be deleted.</c>\n"
		"<cy>Stats and progress will be saved.</c>",
		"Cancel", "Delete", 360.f, nullptr, nullptr);
	alert->setTag(1);
	alert->setBtn2Callback([this, alert](Node*) {
		alert->close();
		auto glm = GameLevelManager::getInstance();
		for (GJGameLevel* l : savedLevelsMatchingSearch(false))
			if (!l->_favourite)
				glm->deleteLevel(l);
		MusicDownloadManager::getInstance()->clearUnusedSongs();
		onSaved();
	});
	alert->show();
}

// LevelBrowserLayer::onRemoveAllFavorites -> FLAlert_Clicked tag 2 (0x3ea2a0): the favorites lose the flag, then Saved
void LevelBrowserLayer::onRemoveAllFavorites()
{
	const bool lists = _searchObject && (int)_searchObject->_screenID == 0x67;
	auto alert = AlertLayer::create("Remove Favorites",
		lists ? "Remove all lists from favorites?\n<cg>Search and folder filters apply.</c>"
		      : "Remove all levels from favorites?\n<cg>Search and folder filters apply.</c>\n<cy>Levels will not be deleted.</c>",
		"Cancel", "Remove", 360.f, nullptr, nullptr);
	alert->setTag(2);
	alert->setBtn2Callback([this, alert, lists](Node*) {
		alert->close();
		if (lists)
		{
			// FLAlert_Clicked tag 2 (0x3ea2a0): every saved list of the folder, then this screen again
			auto glm = GameLevelManager::getInstance();
			for (const auto& l : glm->getSavedLevelLists(_searchObject->_folder))
				glm->deleteLevelList(l);
			Director::getInstance()->replaceScene(TransitionFade::create(0.5f, LevelBrowserLayer::scene(_searchObject)));
			return;
		}
		for (GJGameLevel* l : savedLevelsMatchingSearch(true))
			l->_favourite = false;
		GameLevelManager::getInstance()->saveLevelsToDisk();
		onSaved();
	});
	alert->show();
}

// LevelBrowserLayer::onSavedMode (0x3e8140): Saved <-> Favorite Lists (103, lists mode); GameManager +0x514 remembers
// it for the Creator screen's Saved button
void LevelBrowserLayer::onSavedMode()
{
	if (!_searchObject)
		return;
	const bool fromSaved = _searchObject->_screenID == kGJSearchTypeSavedLevels;
	const int type = fromSaved ? 0x67 : 99;
	GameManager::getInstance()->_savedMode = type;
	auto search = GJSearchObject::create((SearchType)type);
	if (fromSaved) search->_searchMode = 1;
	Director::getInstance()->replaceScene(TransitionFade::create(0.5f, LevelBrowserLayer::scene(search)));
}

// LevelBrowserLayer::onFavorites / onSaved: the same folder and search text on Favorites (100) / Saved (99)
void LevelBrowserLayer::openSavedScreen(int type)
{
	auto search = GJSearchObject::create((SearchType)type);
	if (_searchObject)
	{
		search->_folder = _searchObject->_folder;
		search->_searchQuery = _searchObject->_searchQuery;
	}
	Director::getInstance()->replaceScene(TransitionFade::create(0.5f, LevelBrowserLayer::scene(search)));
}
void LevelBrowserLayer::onFavorites() { openSavedScreen(100); }
void LevelBrowserLayer::onSaved() { openSavedScreen(99); }

int LevelBrowserLayer::selectedCount() const
{
	int n = 0;
	for (GJGameLevel* l : _pageLevels) n += l->_selected ? 1 : 0;
	return n;
}

void LevelBrowserLayer::updateSelection()
{
	if (_strip) _strip->update(selectedCount());
}

// 0x3ea130: all ticked -> none, else all; CustomListView::reloadAll
void LevelBrowserLayer::onSelectAll()
{
	if (_pageLevels.empty()) return;
	const bool all = selectedCount() == (int)_pageLevels.size();
	for (GJGameLevel* l : _pageLevels) l->_selected = !all;
	updateSelection();
	// (CustomListView::reloadAll keeps the scroll position: only the boxes change)
	if (_listView)
		for (Node* item : _listView->getChildren())
			if (auto* cell = levelCellOf(item))
				if (cell->_toggler) cell->_toggler->toggle(cell->m_level->_selected);
}

// 0x3e9560, alert width 380, tag 5 -> 0x3e9e30
void LevelBrowserLayer::onDeleteSelected()
{
	const int n = selectedCount();
	if (n < 1) return;
	auto alert = AlertLayer::create("Delete", fmt::format("Are you sure you want to <cr>delete</c> the <cy>{}</c> selected <cg>levels</c>?", n),
		"Back", "Delete", 380.f, nullptr, nullptr);
	if (auto* bs = dynamic_cast<ButtonSprite*>(alert->button2()->getNormalImage())) bs->updateBGImage(GameToolbox::getTextureString("GJ_button_06.png"));
	alert->setBtn2Callback([this, alert](Node*) {
		alert->close();
		std::vector<GJGameLevel*> picked;
		for (GJGameLevel* l : _pageLevels)
			if (l->_selected) picked.push_back(l);
		if (picked.empty()) return;
		for (GJGameLevel* l : picked) GameLevelManager::getInstance()->deleteLevel(l);
		LocalLevelManager::sharedState()->save();
		loadPage(_searchObject);
		const int count = (int)picked.size();
		addChild(TextAlertPopup::create(count == 1 ? "Level deleted!" : fmt::format("{} levels deleted!", count), 0.5f, 0.6f, 0x96));
	});
	alert->show();
}

// 0x3e9700 + 0x3e97c0
void LevelBrowserLayer::onExportSelected()
{
	std::vector<GJGameLevel*> picked;
	for (GJGameLevel* l : _pageLevels)
		if (l->_selected) picked.push_back(l);
	if (picked.empty()) return;
	retain();
	exportLevels(picked, [this](int n) {
		if (n == 0) AlertLayer::create("Error", "Failed to export levels.", "OK", 250.f, nullptr)->show();
		else if (n > 0) addChild(TextAlertPopup::create(n == 1 ? "Level exported!" : fmt::format("{} levels exported!", n), 0.5f, 0.6f, 0x96));
		release();
	});
}

// 0x3e9ae0 + 0x3e9b20
void LevelBrowserLayer::onImport()
{
	retain();
	LocalLevelManager::sharedState()->importLevels(_searchObject->_folder, [this](int n) {
		if (n == 0) AlertLayer::create("Info", "No levels were imported.", "OK", 250.f, nullptr)->show();
		else if (n > 0 && getParent())
		{
			addChild(TextAlertPopup::create(n == 1 ? "Level imported!" : fmt::format("{} levels imported!", n), 0.5f, 0.6f, 0x96));
			loadPage(_searchObject);
		}
		release();
	});
}

// CreatorLayer::onMapPacks (2.2081 0x9db40): GJSearchObject::create(9) in the browser, the packs list
ax::Scene* CreatorDestinations::mapPacks()
{
	return LevelBrowserLayer::scene(GJSearchObject::create(kGJSearchTypeMapPack));
}

// CreatorLayer::onTopLists (2.2081 0x9d9f0): featured search (type 6) in lists mode
ax::Scene* CreatorDestinations::topLists()
{
	auto search = GJSearchObject::create(kGJSearchTypeFeatured);
	search->_searchMode = 1;
	return LevelBrowserLayer::scene(search);
}

// CreatorLayer::onMyLevels (2.2081 0x9d310): search type 98 in folder 0
ax::Scene* CreatorDestinations::myLevels()
{
	scenetime::installFrameHook();   // (OPENDASH_DBG_SCENETIME: the My Levels entry timings + slow frames)
	scenetime::Scope _st("My Levels scene");
	// 0x136aa0: the mode of +0x510, levels when the online parts are off
	auto gm = GameManager::getInstance();
	const bool lists = gm->_localMode == 0x66 && !gm->getGameVariable("0218") && !gm->getGameVariable("0219") && !gm->getGameVariable("0077");
	auto* search = GJSearchObject::create(lists ? (SearchType)0x66 : kGJSearchTypeMyLevels);
	if (lists) search->_searchMode = 1;
	search->_folder = std::clamp(GameManager::getInstance()->getIntGameVariable("0091"), 0, 999);
	return LevelBrowserLayer::scene(search);
}

// ---- the safe (2.2091) ----

int LevelBrowserLayer::safeMode = 2;   // DAT_1408fe4a4 (.data initial value 2)

// FUN_1403eaf40
GJSearchObject* LevelBrowserLayer::safeSearchObject(int type)
{
	int st;
	if (safeMode == 2)
		st = type == 1 ? 0x16 : type == 2 ? 0x17 : 0x15;
	else
		st = type == 1 ? 0x21 : type == 2 ? 0x22 : 0x20;
	auto search = GJSearchObject::create((SearchType)st);
	search->_uncompletedFilter = safeMode == 1;   // +0x1b4
	return search;
}

// FUN_1403eb1e0: the background (+0x320) colour per safe mode
void LevelBrowserLayer::updateSafeBackground()
{
	if (!_background)
		return;
	Color32 c(0, 102, 255);
	if (_searchObject)
	{
		const int t = (int)_searchObject->_screenID;
		if (t == 0x21) c = Color32(0x33, 0x33, 0x33);
		else if (t == 0x22) c = Color32(0x63, 0x18, 0x7e);
	}
	_background->setColor(c);
}

// FUN_1403eafa0 (the mode buttons): switch mode, swap each node's sprite / grey, load the same kind in the new mode
void LevelBrowserLayer::onSafeMode(int mode)
{
	if (mode == safeMode)
		return;
	safeMode = mode;
	for (int i = 0; i < 3; i++)
	{
		Node* node = _safeModeNodes[i];
		if (!node) continue;
		if (Node* on = node->getChildByTag(1)) on->setVisible(safeMode == i);
		if (Node* off = node->getChildByTag(2)) off->setVisible(safeMode != i);
	}
	const int t = (int)_searchObject->_screenID;
	const int kind = (t == 0x21 || t == 0x16) ? 1 : (t == 0x22 || t == 0x17) ? 2 : 0;
	loadPage(safeSearchObject(kind));
	updateSafeBackground();
}

// FUN_1403eb550: loadPage again with +0x308 = the list's content y, so the new list keeps the scroll position
void LevelBrowserLayer::reloadKeepingScroll()
{
	const bool savedFlag = _restoreScroll;
	const float savedY = _restoreScrollY;
	_restoreScroll = _listView != nullptr;
	_restoreScrollY = _listView ? _listView->getInnerContainerPosition().y : 0.f;
	loadPage(_searchObject);
	_restoreScroll = savedFlag;
	_restoreScrollY = savedY;
}

// DailyRecallUnlockPopup::init (2.2091 0x173c90)
namespace
{
class DailyRecallUnlockPopup : public PopupLayer
{
public:
	std::function<void(bool)> _clicked;

	static DailyRecallUnlockPopup* create(int dailyID, std::function<void(bool)> clicked)
	{
		auto ret = new (std::nothrow) DailyRecallUnlockPopup();
		if (ret && ret->init(dailyID, std::move(clicked)))
		{
			ret->autorelease();
			return ret;
		}
		AX_SAFE_DELETE(ret);
		return nullptr;
	}

	bool init(int id, std::function<void(bool)> clicked)
	{
		if (!PopupLayer::init())
			return false;
		setOpacity(150);
		_clicked = std::move(clicked);

		int cost;
		const char *typeName, *square, *crown;
		if (id > 200000) cost = 5, typeName = "<cd>Event</c>", square = "GJ_square04.png", crown = "gj_eventCrown_001.png";
		else if (id > 100000) cost = 3, typeName = "<cr>Weekly</c>", square = "GJ_square05.png", crown = "gj_weeklyCrown_001.png";
		else cost = 1, typeName = "<cs>Daily</c>", square = "GJ_square02.png", crown = "gj_dailyCrown_001.png";

		const Size win = Director::getInstance()->getCanvasSize();
		const float cx = win.width * 0.5f, cy = win.height * 0.5f;

		auto bg = ui::Scale9Sprite::create(GameToolbox::getTextureString(square), Rect(0, 0, 80, 80));
		if (id >= 100001 && id <= 200000) bg->setColor(Color32(175, 175, 175));
		bg->setContentSize({380.f, 140.f});
		bg->setPosition({cx, cy});
		_mainLayer->addChild(bg, 1);

		auto crownSpr = Sprite::createWithSpriteFrameName(crown);
		crownSpr->setPosition({cx, cy + 70.f + 12.f});
		_mainLayer->addChild(crownSpr, 2);

		auto title = Label::createWithBMFont(GameToolbox::getTextureString("goldFont.fnt"), "Unlock");
		title->setAnchorPoint({0.5f, 1.f});
		title->setScale(0.9f);
		title->setPosition({cx, cy + 70.f - 15.f});
		_mainLayer->addChild(title, 3);

		auto keys = Label::createWithBMFont(GameToolbox::getTextureString("goldFont.fnt"), fmt::format("{}", GameStatsManager::getStat("21")));
		keys->setAnchorPoint({1.f, 0.5f});
		keys->setScale(0.65f);
		keys->setPosition({cx + 190.f - 40.f, cy + 70.f - 16.f});
		_mainLayer->addChild(keys, 3);
		auto key = Sprite::createWithSpriteFrameName("GJ_bigKey_001.png");
		key->setScale(0.7f);
		key->setPosition(keys->getPosition() + Vec2(17.f, -1.5f));
		_mainLayer->addChild(key, 3);

		const std::string text = fmt::format("Unlock this {} level for <cy>{}</c> <cj>{}</c>?\n{}", typeName, cost,
			cost == 1 ? "Demon Key" : "Demon Keys",
			id > 100000 ? "You get <cy>stars</c> and the <cg>chest</c>, nothing else." : "You get <cy>stars</c> only. No diamonds, no bonus.");
		for (int i = 0; i < 2; i++)
		{
			auto area = TextArea::create(text, "chatFont.fnt", 1.f, 352.f, {0.5f, 0.5f}, 20.f);
			area->setPosition({cx + (float)i * 1.5f, cy + 4.f - (float)i * 1.5f});
			if (i == 1)
			{
				area->colorAllCharactersTo(Color32(0, 0, 0));   // (0x702f8c: 0, 0, 0)
				area->setOpacity(100);
			}
			_mainLayer->addChild(area, 3 - i);
		}

		const int number = id > 200000 ? id - 200000 : id > 100000 ? id - 100000 : id;
		auto num = Label::createWithBMFont(GameToolbox::getTextureString("chatFont.fnt"), fmt::format("#{}", number));
		num->setColor(Color32(0, 0, 0));
		num->setOpacity(150);
		num->setAnchorPoint({1.f, 0.f});
		num->setScale(0.6f);
		num->setPosition({cx + 190.f - 7.f, cy - 70.f + 7.f});
		_mainLayer->addChild(num, 3);

		auto menu = GDMenu::create();
		_mainLayer->addChild(menu, 10);
		_buttonMenu = menu;
		auto button = [](std::string_view caption, const std::string& frame) {
			return ButtonSprite::create(caption, 90, 0, 1.f, false, GameToolbox::getTextureString("goldFont.fnt"),
				GameToolbox::getTextureString(frame), 0.f);
		};
		auto cancel = OnlineUI::item(button("Cancel", "GJ_button_04.png"), [this](Node*) { onButton(false); });
		cancel->setTag(0);
		menu->addChild(cancel);
		auto unlock = OnlineUI::item(button("Unlock", "GJ_button_01.png"), [this](Node*) { onButton(true); });
		unlock->setTag(1);
		menu->addChild(unlock);
		menu->alignItemsHorizontallyWithPadding(15.f);
		menu->setPosition({cx, cy - 70.f + 25.f});

		auto info = InfoAlertButton::create("Recall",
			"Recalled levels give <cy>stars</c> and count as completed dailies.\n"
			"No diamonds, no orbs, no daily bonus.\n"
			"<cl>Weekly</c> and <cp>Event</c> levels still give their <cg>chest</c>.", 0.56f);
		menu->addChild(info);
		info->setPosition(menu->convertToNodeSpace({cx - 190.f + 18.f, cy + 70.f - 15.f}));
		return true;
	}

	// FLAlertLayer::onBtn1 / onBtn2: the delegate's FLAlert_Clicked(this, btn2), then the popup closes
	void onButton(bool btn2)
	{
		retain();
		if (_clicked) _clicked(btn2);
		close();
		release();
	}
	void onKeyBack() override { onButton(false); }
};
}

// LevelBrowserLayer::cellPerformedAction (0x3eab00), the safe's actions
void LevelBrowserLayer::cellPerformedAction(LevelCell* cell, int action)
{
	if (!cell || !cell->m_level)
		return;
	if (action == 9)
	{
		// a locked row's key button: the copy (FUN_140148cc0) and its daily id; 1 / 3 / 5 keys (stat "21")
		const int id = cell->m_level->_safeDailyID;
		const int cost = id > 200000 ? 5 : id > 100000 ? 3 : 1;
		const int have = GameStatsManager::getStat("21");
		if (have < cost)
		{
			const char* what = id > 200000 ? "<cd>Event</c> Level" : id > 100000 ? "<cr>Weekly</c> Demon" : "<cs>Daily</c> Level";
			const std::string text = cost == 1 ? fmt::format("You need a <cy>key</c> to\nunlock this {}", what)
			                                   : fmt::format("You need <cl>{}</c> more <cy>keys</c> to\nunlock this {}", cost - have, what);
			AlertLayer::create("Locked", text, "OK", 300.f, nullptr)->show();
			return;
		}
		_recallLevel = LevelCell::safeLevelCopy(cell->m_level);
		if (auto popup = DailyRecallUnlockPopup::create(_recallLevel->_dailyNumber, [this](bool b) { recallClicked(b); }))
			popup->show();
		return;
	}
	if (action == 10)
		onSafeChest(cell);
}

// FLAlert_Clicked tag 7 (0x3eab00's DailyRecallUnlockPopup): unlock with enough keys; the stored level is dropped either way
void LevelBrowserLayer::recallClicked(bool unlock)
{
	GJGameLevel* level = _recallLevel;
	if (!level)
		return;
	if (unlock)
	{
		const int id = level->_dailyNumber;
		if (id > 0 && !GameStatsManager::isInGS33(id))
		{
			const int cost = id <= 200000 ? (id > 100000 ? 3 : 1) : 5;
			const int stat = GameStatsManager::getStat("21");
			if (stat >= cost)
			{
				GameStatsManager::setStat("21", stat - cost);
				// GameStatsManager +0x358 (GS_33): setObject("%i" cost, "%i" id) - the dictionary isInGS33 reads
				GameManager::getInstance()->set<std::string>("gsm_gs33_" + std::to_string(id), std::to_string(cost));
				GameManager::fmodPlayEffect("buyItem03.ogg");
				LevelCell* found = nullptr;
				if (_listView)
					for (Node* item : _listView->getItems())
						if (auto* c = levelCellOf(item); c && c->m_level && c->m_level->_safeDailyID == id)
						{
							found = c;
							break;
						}
				if (found) found->playUnlockEffect();
				else reloadKeepingScroll();
			}
		}
	}
	_recallLevel = nullptr;
}

// FUN_1403eb250 (action 10, the chest): completedDailyLevel(copy); an event whose chest is not taken is downloaded
// first, an item shows RewardUnlockLayer, then the page reloads
void LevelBrowserLayer::onSafeChest(LevelCell* cell)
{
	GJGameLevel* copy = LevelCell::safeLevelCopy(cell->m_level);
	GJRewardItem* item = GameStatsManager::completedDailyLevel(copy);
	if (!item)
	{
		const int id = copy->_dailyNumber;
		if (id > 200000 && !GameStatsManager::hasCompletedDailyLevel(id))
		{
			GameLevelManager::getInstance()->downloadLevel(copy->_levelID, id);
			AlertLayer::create("Chest", "Fetching the chest, tap it again in a moment.", "OK", 300.f, nullptr)->show();
		}
	}
	else
	{
		// 0x3eb488-0x3eb52a
		auto layer = RewardUnlockLayer::create(item->_rewardType, nullptr);
		addChild(layer, 100);
		layer->showCollectReward(item);
	}
	reloadKeepingScroll();   // FUN_1403eb550 after either branch
}
