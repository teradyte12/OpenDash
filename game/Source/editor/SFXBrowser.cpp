// SFXBrowser (0x616760)
#include "editor/SFXBrowser.h"

#include <algorithm>
#include <cmath>
#include <fmt/printf.h>

#include "AlertLayer.h"
#include "ButtonSprite.h"
#include "CommentCell.h"
#include "GameManager.h"
#include "GDMenu.h"
#include "GDTextInput.h"
#include "LevelEditorLayer.h"
#include "MenuItemSpriteExtra.h"
#include "MenuItemToggler.h"
#include "MusicDownloadManager.h"
#include "editor/LevelPagePopups.h"
#include "editor/SetupTriggerPopup.h"
#include "TextAlertPopup.h"
#include "axmol/2d/ActionInterval.h"
#include "axmol/2d/Label.h"
#include "axmol/2d/Sprite.h"
#include "axmol/base/Director.h"
#include "axmol/ui/ListView.h"
#include "axmol/ui/Scale9Sprite.h"
#include "GameToolbox/getTextureString.h"
#include "GameToolbox/nodes.h"

USING_NS_AX;

namespace
{
	constexpr float kListW = 340.f;
	constexpr float kListH = 220.f;

	// the state onClose 0x620830 keeps for the next browser (dword_1409097C0..D8, qword_1408FE5F0)
	struct SavedState
	{
		bool saved = false;      // byte_1409097D8
		int view = 0;            // dword_1409097C0
		int page = 0;            // dword_1409097C4
		int sortType = 0;        // dword_1409097C8
		int folderID = 0;        // dword_1409097CC
		int customFolderID = 0;  // dword_1409097D0
		int lastFolderView = 0;  // dword_1409097D4
		std::string search;      // qword_1408FE5F0
	};
	SavedState& savedState()
	{
		static SavedState s;
		return s;
	}

	// CCMenuItemSpriteExtra's item scale (+0x194 base scale)
	void setItemScale(MenuItemSpriteExtra* item, float s)
	{
		item->useGDItemScale();
		item->Node::setScale(s);
		item->m_fUnselectedScale = s;
		item->m_fSelectedScale = s * item->m_fScaleMult;
	}

	int maxPage(const SFXSearchResult& r, int amount)
	{
		const int count = (int)r.objects.size();
		return count > 0 ? (count - 1) / amount : 0;
	}

	bool editorExists()
	{
		return GameManager::getInstance()->m_levelEditorLayer != nullptr;
	}
}

SFXBrowser::~SFXBrowser()
{
	MusicDownloadManager::getInstance()->removeListener(this);
}

// 0x6166e0
SFXBrowser* SFXBrowser::create(int sfxID, int customSFXID)
{
	auto ret = new (std::nothrow) SFXBrowser();
	if (ret && ret->init(sfxID, customSFXID))
	{
		ret->autorelease();
		return ret;
	}
	AX_SAFE_DELETE(ret);
	return nullptr;
}

// 0x616760
bool SFXBrowser::init(int sfxID, int customSFXID)
{
	if (!PopupLayer::init())
		return false;
	setOpacity(150);   // FLAlertLayer::init(150)
	_noElasticity = true;
	_field440 = sfxID;
	_field400 = customSFXID;
	_compactMode = GameManager::getInstance()->getGameVariable("0148");
	_cellAmount = _compactMode ? 40 : 20;

	const Vec2 win = Director::getInstance()->getVisibleSize();
	const float cx = win.x * 0.5f, cy = win.y * 0.5f;

	auto bg = ui::Scale9Sprite::create(GameToolbox::getTextureString("GJ_square02.png"), Rect(0.f, 0.f, 80.f, 80.f));
	bg->setOpacity(255);
	bg->setContentSize({440.f, 290.f});
	_mainLayer->addChild(bg, -1);
	bg->setPosition(cx, cy);

	auto menu = GDMenu::create();
	_buttonMenu = menu;
	_mainLayer->addChild(menu, 10);

	_nameLabel = Label::createWithBMFont(GameToolbox::getTextureString("bigFont.fnt"), " ");
	_nameLabel->setAnchorPoint({1.f, 0.5f});
	_mainLayer->addChild(_nameLabel, 11);
	_nameLabel->setPosition(cx + 170.f, cy + 113.f);
	_pathLabel = Label::createWithBMFont(GameToolbox::getTextureString("chatFont.fnt"), " ");
	_pathLabel->setOpacity(150);
	_pathLabel->setAnchorPoint({1.f, 0.5f});
	_mainLayer->addChild(_pathLabel, 11);
	_pathLabel->setPosition(_nameLabel->getPosition());
	_infoLabel = Label::createWithBMFont(GameToolbox::getTextureString("chatFont.fnt"), " ");
	_infoLabel->setColor(Color32(0, 0, 0));
	_infoLabel->setOpacity(200);
	_infoLabel->setScale(0.5f);
	_infoLabel->setAnchorPoint({0.5f, 0.5f});
	_mainLayer->addChild(_infoLabel, 11);
	_infoLabel->setPosition(cx, cy - 131.f);

	auto close = MenuItemSpriteExtra::create("GJ_closeBtn_001.png", [this](Node*) { onClose(); });
	menu->addChild(close);
	close->setSizeMult(1.6f);
	close->setPosition(menu->convertToNodeSpace(Vec2(cx - 210.f, cy + 135.f)));

	// the back arrow: two GJ_arrow_01 sprites 15 apart
	auto backSpr = Sprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
	backSpr->setScale(0.6f);
	auto backSpr2 = Sprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
	backSpr->addChild(backSpr2, -1);
	backSpr2->setPosition(backSpr->convertToNodeSpace(Vec2::zero) + Vec2(15.f, 0.f));
	_backButton = MenuItemSpriteExtra::create(backSpr, [this](Node*) { onExitFolder(); });
	_backButton->setSizeMult(1.6f);
	menu->addChild(_backButton);
	_backButton->setPosition(menu->convertToNodeSpace(Vec2(cx - 220.f + 22.f - 5.f, cy - 10.f + 40.f)));

	auto prevSpr = Sprite::createWithSpriteFrameName("GJ_arrow_03_001.png");
	prevSpr->setScale(0.8f);
	_prevButton = MenuItemSpriteExtra::create(prevSpr, [this](Node* s) { onPage(s); });
	_prevButton->setSizeMult(1.2f);
	menu->addChild(_prevButton);
	_prevButton->setPosition(menu->convertToNodeSpace(Vec2(cx - 198.f, cy - 10.f)));
	_prevButton->setTag(0);
	auto nextSpr = Sprite::createWithSpriteFrameName("GJ_arrow_03_001.png");
	nextSpr->setScale(0.8f);
	nextSpr->setFlippedX(true);
	_nextButton = MenuItemSpriteExtra::create(nextSpr, [this](Node* s) { onPage(s); });
	_nextButton->setSizeMult(1.5f);
	menu->addChild(_nextButton);
	_nextButton->setPosition(menu->convertToNodeSpace(Vec2(cx + 198.f, cy - 10.f)));
	_nextButton->setTag(1);

	auto refreshSpr = Sprite::createWithSpriteFrameName("GJ_updateBtn_001.png");
	refreshSpr->setScale(0.6f);
	_refreshButton = MenuItemSpriteExtra::create(refreshSpr, [this](Node*) { onUpdateLibrary(true); });
	menu->addChild(_refreshButton);
	_refreshButton->setPosition(menu->convertToNodeSpace(Vec2(cx + 210.f, cy + 135.f)));
	_refreshButton->setVisible(false);

	auto sortSpr = ButtonSprite::create(Sprite::createWithSpriteFrameName("GJ_sortIcon_001.png"), 32, 0, 32.f, 1.f, true,
										GameToolbox::getTextureString("GJ_button_01.png"), false);
	sortSpr->setSpriteOffset({-0.5f, -1.5f});
	sortSpr->updateSpriteBGSize();
	auto sortBtn = MenuItemSpriteExtra::create(sortSpr, [this](Node*) { onSorting(); });
	menu->addChild(sortBtn);
	const Vec2 sortPos = menu->convertToNodeSpace(Vec2(cx + 196.f, cy + 75.f));
	sortBtn->setPosition(sortPos);
	setItemScale(sortBtn, 0.75f);
	auto compactSpr = ButtonSprite::create(Sprite::createWithSpriteFrameName("GJ_smallModeIcon_001.png"), 32, 0, 32.f, 1.f, true,
										   GameToolbox::getTextureString("GJ_button_01.png"), false);
	auto compactBtn = MenuItemSpriteExtra::create(compactSpr, [this](Node*) { onToggleCompactMode(); });
	menu->addChild(compactBtn);
	compactBtn->setPosition(sortPos + Vec2(0.f, -40.f));
	setItemScale(compactBtn, 0.75f);

	// the view buttons: favourites, recent, this level (editor only)
	const float viewX = cx - 196.f;
	float viewY = (editorExists() ? 100.f : 75.f) + cy - 145.f;
	auto viewButton = [&](Sprite* icon, int tag) {
		auto spr = ButtonSprite::create(icon, 32, 0, 32.f, 1.3f, true, GameToolbox::getTextureString("GJ_button_01.png"), false);
		spr->setSpriteOffset({0.f, -1.f});
		spr->updateSpriteBGSize();
		auto item = MenuItemSpriteExtra::create(spr, [this](Node* s) { onToggleView(s); });
		item->setTag(tag);
		menu->addChild(item);
		item->setPosition(menu->convertToNodeSpace(Vec2(viewX, viewY)));
		setItemScale(item, 0.55f);
		viewY -= 25.f;
		return item;
	};
	_favoritesButton = viewButton(Sprite::createWithSpriteFrameName("gj_heartOn_001.png"), 1);
	auto timeIcon = Sprite::createWithSpriteFrameName("GJ_timeIcon_001.png");
	timeIcon->setScale(1.3f);
	_recentButton = viewButton(timeIcon, 2);
	if (editorExists())
	{
		auto hammer = Sprite::createWithSpriteFrameName("GJ_hammerIcon_001.png");
		hammer->setScale(1.2f);
		_levelButton = viewButton(hammer, 3);
	}
	// view 4: the custom SFX tree
	auto customSpr = Sprite::createWithSpriteFrameName("GJ_customSFXButton_001.png");
	customSpr->setScale(0.9f);
	_customButton = MenuItemSpriteExtra::create(customSpr, [this](Node* s) { onToggleView(s); });
	_customButton->setTag(4);
	_customButton->setSizeMult(1.2f);
	menu->addChild(_customButton);
	_customButton->setPosition(menu->convertToNodeSpace(Vec2(cx - 220.f + 10.f, cy - 145.f + 10.f)));

	// the changelog button (GJ_infoIcon_001 -> 0x61eeb0, SFXChangelogPopup) is not ported

	_findButton = MenuItemSpriteExtra::create("gj_findBtn_001.png", [this](Node*) { onToggleSearch(); });
	menu->addChild(_findButton);
	_findButton->setPosition(menu->convertToNodeSpace(Vec2(cx - 196.f, cy + 75.f)));

	auto searchBG = ui::Scale9Sprite::create(GameToolbox::getTextureString("square02b_small.png"), Rect(0.f, 0.f, 40.f, 40.f));
	searchBG->setContentSize({230.f, 22.f});
	searchBG->setColor(Color32(28, 44, 117));
	searchBG->setPosition(cx - 53.f, cy + 116.f);
	searchBG->setVisible(false);
	_mainLayer->addChild(searchBG, 11);
	_searchBG = searchBG;

	_searchInput = GDTextInput::create(220.f, 22.f, "Search SFX...", GameToolbox::getTextureString("bigFont.fnt"));
	_searchInput->setLabelPlaceholderColor(Color32(150, 150, 150));
	_searchInput->setLabelPlaceholderScale(0.45f);
	_searchInput->setMaxLabelScale(0.45f);
	_searchInput->setMaxLabelWidth(210.f);
	_searchInput->onTextChanged = [this](GDTextInput*) { textChanged(); };
	_searchInput->setCharLimit(60);
	_searchInput->setPosition(cx - 53.f, cy + 117.f);
	_searchInput->setVisible(false);
	_searchInput->setTouchEnabled(false);
	_mainLayer->addChild(_searchInput, 12);

	auto clearSpr = Sprite::createWithSpriteFrameName("GJ_longBtn07_001.png");
	clearSpr->setScale(0.45f);
	_clearSearchButton = MenuItemSpriteExtra::create(clearSpr, [this](Node*) { onClearSearchText(); });
	menu->addChild(_clearSearchButton);
	_clearSearchButton->setPosition(menu->convertToNodeSpace(Vec2(cx - 168.f + 220.f + 14.f, cy + 116.f)));
	_clearSearchButton->setVisible(false);
	_searchControls.push_back(_clearSearchButton);
	// the settings button (placed by updateSelectionUI) and the custom tree's buttons, all hidden until updateSelectionUI
	auto settingsSpr = Sprite::createWithSpriteFrameName("GJ_optionsBtn02_001.png");
	settingsSpr->setScale(0.45f);
	_settingsButton = MenuItemSpriteExtra::create(settingsSpr, [this](Node*) { onSettings(); });
	menu->addChild(_settingsButton);
	_settingsButton->setSizeMult(1.2f);
	_settingsButton->setVisible(false);
	auto customItem = [&](const char* frame, std::function<void()> cb, float x) {
		auto item = MenuItemSpriteExtra::create(Sprite::createWithSpriteFrameName(frame), [cb](Node*) { cb(); });
		menu->addChild(item);
		item->setSizeMult(1.2f);
		item->setVisible(false);
		item->setPosition(menu->convertToNodeSpace(Vec2(cx + x, cy + 116.f)));
		return item;
	};
	_newFolderButton = customItem("newFolderBtn_001.png", [this] { onNewFolder(); }, -152.f);
	_selectAllButton = customItem("threadBtn_selectAll_001.png", [this] { onSelectAll(); }, -120.f);
	// (the editor's import / replace / share / export / import file buttons are not ported)
	_moveButton = customItem("moveFolderBtn_001.png", [] {}, -88.f);   // 0x61c120: SFXFolderPickerPopup, not ported
	_deleteButton = customItem("threadBtn_delete_001.png", [this] { onDeleteSelected(); }, -56.f);
	_selectedLabel = Label::createWithBMFont(GameToolbox::getTextureString("bigFont.fnt"), " ");
	_selectedLabel->setAnchorPoint({0.f, 0.5f});
	_selectedLabel->setScale(0.4f);
	_mainLayer->addChild(_selectedLabel, 11);
	_selectedLabel->setVisible(false);

	_pageLabel = Label::createWithBMFont(GameToolbox::getTextureString("goldFont.fnt"), " ");
	_mainLayer->addChild(_pageLabel, 10);
	_pageLabel->setPosition(cx + 220.f - 50.f, cy + 145.f - 7.f);
	_pageLabel->setAnchorPoint({1.f, 1.f});
	_pageLabel->setScale(0.4f);

	// LoadingCircleSprite::create(1.0) 0x78ba0
	_circleSprite = Sprite::create(GameToolbox::getTextureString("loadingCircle.png"));
	_circleSprite->setBlendFunc(BlendFunc::ADDITIVE);
	_circleSprite->runAction(RepeatForever::create(RotateBy::create(1.f, 360.f)));
	_mainLayer->addChild(_circleSprite);
	_circleSprite->setPosition(cx, cy);

	auto mdm = MusicDownloadManager::getInstance();
	MusicDownloadManager::Listener l;
	l.musicActionFinished = [this](int action) { musicActionFinished(action); };
	l.musicActionFailed = [this](int action) { musicActionFailed(action); };
	mdm->addListener(this, std::move(l));
	if (!mdm->isSFXLibraryLoaded())
		mdm->parseSFXLibrary();
	trySetupSFXBrowser();
	return true;
}

// 0x6189a0
void SFXBrowser::trySetupSFXBrowser()
{
	auto mdm = MusicDownloadManager::getInstance();
	if (mdm->isSFXLibraryLoaded())
		setupSFXBrowser();
	else if (mdm->hasCustomContentURL())
		mdm->downloadSFXLibrary();
	else
		mdm->getCustomContentURL();
}

// 0x618920 (a null sender = the automatic check)
void SFXBrowser::onUpdateLibrary(bool fromButton)
{
	_autoUpdating = !fromButton;
	auto mdm = MusicDownloadManager::getInstance();
	if (mdm->hasCustomContentURL())
	{
		_gettingURL = false;
		mdm->tryUpdateSFXLibrary();
	}
	else
	{
		_gettingURL = true;
		mdm->getCustomContentURL();
	}
}

// 0x619720
void SFXBrowser::musicActionFinished(int action)
{
	if (action == 2 && _gettingURL)
		onUpdateLibrary(false);
	else
		trySetupSFXBrowser();
}

// 0x6197c0
void SFXBrowser::musicActionFailed(int action)
{
	_circleSprite->stopActionByTag(0);
	_circleSprite->setOpacity(0);
	_circleSprite->setVisible(false);
	if (action == 4 && !_autoUpdating)
		addChild(TextAlertPopup::create("SFX Library is the latest version.", 1.f, 0.5f, 150, ""), 100);
}

// 0x618a20
void SFXBrowser::setupSFXBrowser()
{
	auto mdm = MusicDownloadManager::getInstance();
	auto& saved = savedState();

	if (_searchResult)
	{
		// the library was parsed again: the same view, query, folder and page on the new objects
		auto r = std::make_shared<SFXSearchResult>(_field440);
		r->view = _searchResult->view;
		r->query = _searchResult->query;
		const SFXInfo* folder = nullptr;
		if (const SFXInfo* old = _searchResult->folder())
			folder = old->customID > 0 ? mdm->getCustomSFXFolder(old->customID) : mdm->getSFXFolderObjectForID(old->id);
		if (!folder)
			folder = r->view == 4 ? mdm->customSFXRoot() : mdm->getSFXFolderObjectForID(1);
		r->setFolder(folder);
		if (r->view == 3)
			r->refreshLevelIDList();
		r->updateObjects(_sortType);
		r->page = std::min(_searchResult->page, maxPage(*r, _cellAmount));
		setupList(r);
		return;
	}

	const bool restore = _field440 == 0 && saved.saved;
	if (restore)
		_sortType = saved.sortType;
	auto r = std::make_shared<SFXSearchResult>(_field440);
	// +0x400: the tree's entry for the pair, else a name the editor level keeps for it (LevelSettingsObject 0x40d2d0), else
	// none (the editor's own name map 0x189b70 is not ported)
	const SFXInfo* custom = nullptr;
	bool levelNamed = false;
	if (_field400 > 0)
	{
		custom = mdm->getCustomSFX(_field400);
		if (custom && (custom->folder || custom->id != _field440))
			custom = nullptr;
		if (!custom)
		{
			if (auto editor = GameManager::getInstance()->m_levelEditorLayer)
			{
				const auto names = editor->levelSFXNames();
				auto it = names.find({_field400, _field440});
				levelNamed = it != names.end() && !it->second.empty();
			}
			if (!levelNamed)
				_field400 = 0;
		}
	}
	const SFXInfo* folder = nullptr;
	if (restore && saved.folderID > 0)
		folder = mdm->getSFXFolderObjectForID(saved.folderID);
	if (!folder)
		folder = mdm->getSFXFolderObjectForID(_field440);
	if (!folder)
		folder = mdm->getSFXFolderObjectForID(1);
	r->setFolder(folder);
	_savedLibraryFolderID = folder ? folder->id : 1;
	_savedCustomFolderID = saved.customFolderID;

	if (custom)
	{
		r->view = 4;
		const SFXInfo* f = mdm->getCustomSFXFolder(custom->folderID);
		r->setFolder(f ? f : mdm->customSFXRoot());
		_lastFolderView = 4;
	}
	else if (levelNamed)
	{
		r->view = 3;
		r->refreshLevelIDList();
		if (!restore)
			_lastFolderView = 0;
	}
	if (!restore)
	{
		if (!custom && !levelNamed)
		{
			r->view = 0;
			_lastFolderView = 0;
		}
		r->updateObjects(_sortType);
		r->page = r->getSelectedPage(custom || levelNamed ? _field400 : _field440, _cellAmount);
	}
	else
	{
		r->query = saved.search;
		int view = saved.view;
		if (view == 3 && !editorExists())
			view = 0;
		r->view = view;
		if (view == 3)
			r->refreshLevelIDList();
		else if (view == 4)
		{
			const SFXInfo* f = saved.customFolderID > 0 ? mdm->getCustomSFXFolder(saved.customFolderID) : nullptr;
			r->setFolder(f ? f : mdm->customSFXRoot());
		}
		_lastFolderView = saved.lastFolderView;
		r->updateObjects(_sortType);
		r->page = std::min(std::max(saved.page, 0), maxPage(*r, _cellAmount));
		if (!saved.search.empty())
		{
			_searchActive = true;
			_findButton->setSpriteFrame("gj_findBtnOff_001.png");
			_searchBG->setVisible(true);
			_searchInput->setVisible(true);
			_searchInput->setTouchEnabled(true);
			_searchInput->setString(saved.search);
			for (Node* n : _searchControls) n->setVisible(true);
		}
	}
	_snapToSelected = true;
	setupList(r);
	_snapToSelected = false;
	if (!mdm->isUpdatingSFXLibrary())
		onUpdateLibrary(false);
}

float SFXBrowser::listScrollY() const
{
	return _list ? _list->getInnerContainerPosition().y : 0.f;
}

// 0x619900
void SFXBrowser::setupList(std::shared_ptr<SFXSearchResult> result)
{
	auto mdm = MusicDownloadManager::getInstance();
	const Vec2 win = Director::getInstance()->getVisibleSize();
	if (_libraryVersion > 0 && _libraryVersion != mdm->sfxLibraryVersion())
		addChild(TextAlertPopup::create(fmt::sprintf("SFX Library Updated to version %i", mdm->sfxLibraryVersion()), 1.f, 0.5f, 150, ""), 100);
	_libraryVersion = mdm->sfxLibraryVersion();
	_infoLabel->setString(fmt::sprintf("SFX Library Version %i. SFX Count: %i", mdm->sfxLibraryVersion(), mdm->sfxLibraryCount()));
	_circleSprite->stopActionByTag(0);
	_circleSprite->setOpacity(0);
	_circleSprite->setVisible(false);
	_searchResult = result;
	const SFXInfo* folder = result->folder();

	_backButton->setVisible(!_searchActive && (result->view == 0 || result->view == 4) && folder && folder->folderID > 0 &&
							result->query.empty());
	std::string name;
	std::string path;
	if (result->view == 1)
		name = "Favorites";
	else if (result->view == 2)
		name = "Recent";
	else if (result->view == 3)
		name = "This Level";
	else if (folder && result->view == 4)
	{
		name = folder->name;
		path = mdm->customSFXFolderPath(folder->customID);
	}
	else if (folder)
	{
		name = folder->name;
		// the folder's ancestors (at most 10), "A \ B \ "
		int i = 0;
		const SFXInfo* f = mdm->getSFXFolderObjectForID(folder->id);
		for (f = f ? mdm->getSFXFolderObjectForID(f->folderID) : nullptr; f && i < 10; f = mdm->getSFXFolderObjectForID(f->folderID))
		{
			++i;
			path.insert(0, " \\ ");
			path.insert(0, f->name);
		}
	}
	_nameLabel->setString(name);
	GameToolbox::limitLabelWidth(_nameLabel, 150.f, 0.5f, 0.f);
	_nameLabel->setVisible(!_searchActive);
	_folderPath = path;
	fitFolderPath();

	// this page's entries
	_pageObjects.clear();
	const int first = result->page * _cellAmount;
	for (int i = first; i < first + _cellAmount && i < (int)result->objects.size(); i++) _pageObjects.push_back(result->objects[i]);

	if (_listLayer)
	{
		_listLayer->removeFromParent();
		_listLayer = nullptr;
		_list = nullptr;
	}
	// CustomListView type 21 (60 tall) / 22 compact (20 tall) in a GJCommentListLayer (50, 50, 50) 340 x 220, blue frame
	const float cellH = _compactMode ? 20.f : 60.f;
	auto list = ui::ListView::create();
	list->setDirection(ui::ScrollView::Direction::VERTICAL);
	list->setBounceEnabled(true);
	list->setScrollBarEnabled(false);
	list->setClippingEnabled(true);
	list->setClippingType(ui::Layout::ClippingType::SCISSOR);
	list->setContentSize({kListW, kListH});
	list->setAnchorPoint({0.f, 0.f});
	list->setPosition({0.f, 0.f});
	int snapIndex = -1;
	for (int i = 0; i < (int)_pageObjects.size(); i++)
	{
		list->pushBackCustomItem(CustomSFXCell::create(this, *_pageObjects[i], i, _compactMode, kListW, cellH));
		if (snapIndex < 0 && _pageObjects[i]->id == getSelectedCellIdx())
			snapIndex = i;
	}
	_list = list;
	auto framed = CommentCell::createListLayer(list, Color32(50, 50, 50, 255), kListW, kListH, true);
	_mainLayer->addChild(framed, 9);
	framed->setPosition((win.x - kListW) * 0.5f, (win.y - kListH) * 0.5f - 10.f);
	_listLayer = framed;
	// CustomListView::setupList 0x146240 (types 21 / 22): moveToTop, then the selected row towards the middle
	list->forceDoLayout();
	const float lowest = kListH - (float)_pageObjects.size() * cellH;
	float y = std::min(lowest, 0.f);
	if (shouldSnapToSelected() && snapIndex >= 0 && _pageObjects.size() != 1 && (float)(snapIndex - 1) * cellH > kListH * 0.5f)
		y += (float)(snapIndex + 1) * cellH - kListH * 0.5f - cellH * 0.5f;
	list->setInnerContainerPosition(Vec2(0.f, std::clamp(y, std::min(lowest, 0.f), 0.f)));

	_refreshButton->setVisible(true);
	updateSelectionUI();
	auto bgFor = [&](MenuItemSpriteExtra* b, int view) {
		if (auto spr = dynamic_cast<ButtonSprite*>(b->m_pSprite))
			spr->updateBGImage(GameToolbox::getTextureString(result->view == view ? "GJ_button_02.png" : "GJ_button_01.png"));
	};
	bgFor(_favoritesButton, 1);
	bgFor(_recentButton, 2);
	if (_levelButton)
		bgFor(_levelButton, 3);
	_customButton->setSpriteFrame(_lastFolderView == 4 ? "GJ_mainSFXButton_001.png" : "GJ_customSFXButton_001.png");
	updatePageLabel();
}

// 0x61a4b0: the custom tree's buttons (a row beside the search box while searching) and the settings button
void SFXBrowser::updateSelectionUI()
{
	if (!_searchResult || !_newFolderButton)
		return;
	const bool tree = _searchResult->view == 4;
	const bool search = _searchActive;
	_newFolderButton->setVisible(tree && !search);
	// the search row (not its clear button) gives way to the tree's buttons
	for (Node* n : _searchControls)
		if (n != _clearSearchButton)
			n->setVisible(search && !tree);
	const Vec2 win = Director::getInstance()->getVisibleSize();
	const float y = win.y * 0.5f + 110.f + 6.f;
	const float x = win.x * 0.5f - 170.f + 2.f;
	const float offset = (float)(search ? 265 : 48);
	const float step = search ? 21.6f : 32.f;
	const float scale = search ? 0.7f : 1.f;
	const float rowY = search ? y - 2.f : y;
	auto* menu = _settingsButton->getParent();
	_settingsButton->setPosition(menu->convertToNodeSpace(Vec2(x + 328.f, y - 2.f)));
	_settingsButton->setVisible(search);
	MenuItemSpriteExtra* row[] = {_selectAllButton, _moveButton, _deleteButton};
	for (int i = 0; i < 3; i++)
	{
		setItemScale(row[i], scale);
		row[i]->setPosition(menu->convertToNodeSpace(Vec2(x + offset + (float)i * step, rowY)));
	}
	_selectedLabel->setPosition(x + offset + step + step + 18.f, y);
	const int count = (int)_selectedCustomIDs.size();
	_selectAllButton->setVisible(tree);
	_moveButton->setVisible(tree && count > 0);
	_deleteButton->setVisible(tree && count > 0);
	if (tree && count > 0 && !search)
	{
		_selectedLabel->setVisible(true);
		_selectedLabel->setString(fmt::sprintf("(%i)", count));
		GameToolbox::limitLabelWidth(_selectedLabel, 40.f, 0.4f, 0.f);
	}
	else
		_selectedLabel->setVisible(false);
	fitFolderPath();
}

// 0x61a9f0: the path label left of the name, cut to "... \ " + the last folders until it fits
void SFXBrowser::fitFolderPath()
{
	if (!_pathLabel || !_nameLabel)
		return;
	_pathLabel->setVisible(!_searchActive);
	_pathLabel->setPosition(_nameLabel->getPosition() + Vec2(-(_nameLabel->getContentSize().width * _nameLabel->getScale()) - 2.f, 0.f));
	if (_searchActive || _folderPath.empty())
	{
		_pathLabel->setString("");
		return;
	}
	const Vec2 win = Director::getInstance()->getVisibleSize();
	// right of the visible custom tree buttons and the selection count
	float left = win.x * 0.5f - 170.f;
	Node* rightOf[] = {_newFolderButton, _selectAllButton, _moveButton, _deleteButton, _selectedLabel};
	for (Node* n : rightOf)
	{
		if (!n || !n->isVisible() || !n->getParent())
			continue;
		const Rect box = n->getBoundingBox();
		const Vec2 world = n->getParent()->convertToWorldSpace(Vec2(box.getMaxX(), box.getMidY()));
		left = std::max(left, _mainLayer->convertToNodeSpace(world).x);
	}
	const float maxW = _pathLabel->getPositionX() - left - 10.f;
	std::string path = _folderPath;
	std::string suffix;
	if (path.size() >= 3 && path.compare(path.size() - 3, 3, " \\ ") == 0)
	{
		path.resize(path.size() - 3);
		suffix = " \\ ";
	}
	_pathLabel->setString(path + suffix);
	if (!path.empty())
	{
		std::vector<size_t> ends;   // the end of every " \ "
		for (size_t pos = path.find(" \\ "); pos != std::string::npos; pos = path.find(" \\ ", pos + 3)) ends.push_back(pos + 3);
		const int segments = (int)ends.size() + 1;
		for (int keep = segments - 1; keep >= 1 && _pathLabel->getContentSize().width * 0.6f > maxW; --keep)
		{
			// sub_140070550: "... \ " + the last `keep` folders
			std::string cut = path;
			const int count = (int)ends.size();
			if (keep > 0 && count > keep)
				cut = "... \\ " + path.substr(ends[count - keep]);
			_pathLabel->setString(cut + suffix);
		}
	}
	GameToolbox::limitLabelWidth(_pathLabel, std::max(maxW, 1.f), 0.6f, 0.45f);
	if (_pathLabel->getContentSize().width * _pathLabel->getScale() > maxW)
		_pathLabel->setString("");
}

// 0x6203b0
void SFXBrowser::updatePageLabel()
{
	if (!_searchResult)
		return;
	const int count = (int)_searchResult->objects.size();
	const int page = _searchResult->page;
	const int last = maxPage(*_searchResult, _cellAmount);
	if (count == 0)
		_pageLabel->setString("No matches");
	else
		_pageLabel->setString(fmt::sprintf("%i to %i of %i", page * _cellAmount + 1, std::min(page * _cellAmount + _cellAmount, count), count));
	_prevButton->setVisible(page > 0);
	_nextButton->setVisible(page < last);
}

// 0x61bcc0
void SFXBrowser::rebuildContent()
{
	if (!_searchResult)
		return;
	if (_searchResult->view == 3)
		_searchResult->refreshLevelIDList();
	_searchResult->updateObjects(_sortType);
	_searchResult->page = std::min(_searchResult->page, maxPage(*_searchResult, _cellAmount));
	setupList(_searchResult);
}

// 0x61b7d0
void SFXBrowser::restoreListScroll(float y)
{
	if (!_list)
		return;
	const float innerH = _list->getInnerContainerSize().height;
	if (innerH > kListH)
		_list->setInnerContainerPosition(Vec2(0.f, std::clamp(y, kListH - innerH, 0.f)));
}

// 0x61b360
void SFXBrowser::onToggleView(Node* sender)
{
	if (!_searchResult)
		return;
	int view = sender->getTag();
	if (view == 4)
	{
		// the custom button switches between the two trees
		if (_lastFolderView == 4)
			view = 0;
	}
	else if (_searchResult->view == view)
		view = _lastFolderView;
	switchToView(view);
}

// 0x61b3d0
void SFXBrowser::switchToView(int view)
{
	auto mdm = MusicDownloadManager::getInstance();
	const int oldView = _searchResult->view;
	const float scroll = listScrollY();
	if (const SFXInfo* f = _searchResult->folder())
	{
		if (oldView == 0)
		{
			_savedLibraryFolderID = f->id;
			_savedLibraryPage = _searchResult->page;
			_savedLibraryScroll = scroll;
		}
		else if (oldView == 4)
		{
			_savedCustomFolderID = f->customID;
			_savedCustomPage = _searchResult->page;
			_savedCustomScroll = scroll;
		}
	}
	if (view != 4)
		_selectedCustomIDs.clear();
	_searchResult->view = view;
	if ((view & ~4) == 0)
		_lastFolderView = view;
	bool restoreScroll = false;
	float restoreY = 0.f;
	if (view == 4)
	{
		const SFXInfo* f = _savedCustomFolderID > 0 ? mdm->getCustomSFXFolder(_savedCustomFolderID) : nullptr;
		_searchResult->setFolder(f ? f : mdm->customSFXRoot());
		_searchResult->page = _savedCustomPage;
		restoreScroll = true;
		restoreY = _savedCustomScroll;
	}
	else if (view == 0 && oldView != 0)
	{
		if (const SFXInfo* f = mdm->getSFXFolderObjectForID(_savedLibraryFolderID > 0 ? _savedLibraryFolderID : 1))
			_searchResult->setFolder(f);
		_searchResult->page = _savedLibraryPage;
		restoreScroll = true;
		restoreY = _savedLibraryScroll;
	}
	else
	{
		if (view == 3)
			_searchResult->refreshLevelIDList();
		_searchResult->page = 0;
	}
	_searchResult->updateObjects(_sortType);
	_searchResult->page = std::min(_searchResult->page, maxPage(*_searchResult, _cellAmount));
	setupList(_searchResult);
	if (restoreScroll)
		restoreListScroll(restoreY);
}

// 0x6202e0
void SFXBrowser::onPage(Node* sender)
{
	if (!_searchResult)
		return;
	const int pages = (int)_searchResult->objects.size() / _cellAmount;
	const int page = _searchResult->page + (sender->getTag() == 1 ? 1 : -1);
	if (page < 0)
	{
		if (page == -1)
			onExitFolder();
	}
	else if (page <= pages)
	{
		_searchResult->page = page;
		setupList(_searchResult);
	}
}

// 0x620590
void SFXBrowser::onExitFolder()
{
	if (!_searchResult || (_searchResult->view != 0 && _searchResult->view != 4))
		return;
	auto mdm = MusicDownloadManager::getInstance();
	const SFXInfo* folder = _searchResult->folder();
	if (!folder)
		return;
	const bool tree = _searchResult->view == 4;
	const int id = tree ? folder->customID : folder->id;
	const SFXInfo* parent = tree ? mdm->getCustomSFXFolder(folder->folderID) : mdm->getSFXFolderObjectForID(folder->folderID);
	if (!parent)
		return;
	_searchResult->setFolder(parent);
	_searchResult->updateObjects(_sortType);
	auto it = _folderPositions.find({_searchResult->view, id});
	const bool found = it != _folderPositions.end();
	if (found)
		_searchResult->page = std::min(it->second.first, maxPage(*_searchResult, _cellAmount));
	else
		_searchResult->page = _searchResult->getSelectedPage(id, _cellAmount);
	setupList(_searchResult);
	if (found)
	{
		restoreListScroll(it->second.second);
		_folderPositions.erase(it);
	}
}

// 0x61f960 (list types 21 / 22): 1 = a row's folder / select button, 6 = rename a custom entry, 7 = file a sound in a
// custom folder, 8 = select a custom entry
bool SFXBrowser::cellPerformedAction(CustomSFXCell* cell, int action)
{
	if (!cell || !_searchResult || !cell->object())
		return true;
	auto mdm = MusicDownloadManager::getInstance();
	const SFXInfo obj = *cell->object();
	const bool registered = mdm->isRegisteredCustomSFX(obj);
	if (action == 1)
	{
		if (obj.folder)
		{
			const SFXInfo* folder = obj.customID > 0 ? mdm->getCustomSFX(obj.customID) : mdm->getSFXObject(obj.id);
			if (!folder)
				return true;
			auto r = std::make_shared<SFXSearchResult>(_field440);
			r->view = _searchResult->view;
			r->setFolder(folder);
			r->updateObjects(_sortType);
			r->page = 0;
			if (!_searchActive)
				_folderPositions[{_searchResult->view, _searchResult->view == 4 ? obj.customID : obj.id}] = {_searchResult->page, listScrollY()};
			else
			{
				setSearchActive(false);
				_searchInput->detach();
				_searchInput->setString("");
			}
			setupList(r);
			return true;
		}
		_field440 = obj.id;
		_field400 = obj.customID;
		_selectedCell = true;
		mdm->addRecentSFX(obj.id, obj.customID);
		reloadRows();
	}
	else if (action == 7)
	{
		// a sound not in the tree yet: SFXFolderPickerPopup (mode 0) names it and picks the folder; the picker is not ported
		if (!obj.folder && !registered)
		{
			_addSFXID = obj.id;
			_addCustomID = obj.customID;
		}
	}
	else if (action == 6)
	{
		if (obj.customID <= 1 || !registered)
			return true;
		_renameID = obj.customID;
		auto popup = showSetTextPopup(obj.name, "Name", 30, obj.folder ? "Rename Folder" : "Rename Sound", "OK", false, 0.f, true, 1, 0,
									  nullptr, [this](const std::string& text) { setTextPopupClosed(text); });
		const Size size = Director::getInstance()->getVisibleSize();
		auto label = [&](const std::string& text) {
			auto l = Label::createWithBMFont(GameToolbox::getTextureString("chatFont.fnt"), text);
			l->setColor(Color32(0, 0, 0));
			l->setOpacity(200);
			l->setScale(0.6f);
			popup->_mainLayer->addChild(l);
			return l;
		};
		if (!obj.folder)
		{
			// 0x3a8030: "<sfx id>: <library name>" above the field
			const SFXInfo* lib = mdm->getSFXObject(obj.id);
			auto l = label(fmt::sprintf("%i: %s", obj.id, lib ? lib->name : std::string()));
			GameToolbox::limitLabelWidth(l, 280.f, 0.6f, 0.3f);
			l->setPosition(size.width * 0.5f, size.height * 0.5f + 33.f);
		}
		// 0x3a8150: the folders below it, cut to the last ones ("... / ") while wider than 280
		const std::string path = mdm->customSFXDisplayPath(obj);
		auto l = label(path);
		if (!path.empty())
		{
			std::vector<size_t> ends;
			for (size_t pos = path.find(" / "); pos != std::string::npos; pos = path.find(" / ", pos + 3)) ends.push_back(pos + 3);
			for (int keep = (int)ends.size(); keep >= 1 && l->getContentSize().width * 0.6f > 280.f; --keep)
				l->setString("... / " + path.substr(ends[ends.size() - keep]));
		}
		GameToolbox::limitLabelWidth(l, 280.f, 0.6f, 0.3f);
		l->setPosition(size.width * 0.5f, size.height * 0.5f - 22.f);
	}
	else if (action == 8)
	{
		if (obj.customID <= 1 || !registered)
			return true;
		if (!_selectedCustomIDs.erase(obj.customID))
			_selectedCustomIDs.insert(obj.customID);
		updateSelectionUI();
	}
	return true;
}

// TableView::reloadAll: the rows again, the list where it was
void SFXBrowser::reloadRows()
{
	const float scroll = listScrollY();
	setupList(_searchResult);
	if (_list)
	{
		const float innerH = _list->getInnerContainerSize().height;
		_list->setInnerContainerPosition(Vec2(0.f, std::clamp(scroll, std::min(kListH - innerH, 0.f), 0.f)));
	}
}

void SFXBrowser::scheduleRebuild()
{
	scheduleOnce([this](float) { rebuildContent(); }, 0.f, "od_sfxRebuild");
}

// 0x61bd50
void SFXBrowser::onNewFolder()
{
	if (!_searchResult || _searchResult->view != 4)
		return;
	_renameID = 0;
	showSetTextPopup("", "Folder Name", 30, "New Folder", "Create", false, 0.f, false, 1, 0, nullptr,
					 [this](const std::string& text) { setTextPopupClosed(text); });
}

// 0x61e530 (the level import, +0x3b8, is not ported)
void SFXBrowser::setTextPopupClosed(const std::string& text)
{
	auto mdm = MusicDownloadManager::getInstance();
	if (_renameID <= 1)
	{
		if (!text.empty() && _searchResult && _searchResult->view == 4)
			if (const SFXInfo* folder = _searchResult->folder())
				mdm->createCustomSFXFolder(text, folder->customID, 0);
	}
	else
	{
		mdm->renameCustomSFX(_renameID, text);
		_renameID = 0;
	}
	scheduleRebuild();
}

// 0x61bee0: the shown entries of the tree; all selected already = none
void SFXBrowser::onSelectAll()
{
	if (!_searchResult || _searchResult->view != 4)
		return;
	auto mdm = MusicDownloadManager::getInstance();
	std::vector<int> ids;
	for (const SFXInfo* o : _searchResult->objects)
		if (o->customID > 1 && mdm->isRegisteredCustomSFX(*o))
			ids.push_back(o->customID);
	if (ids.empty())
		return;
	bool all = true;
	for (int id : ids) all = all && _selectedCustomIDs.contains(id);
	for (int id : ids)
	{
		if (all)
			_selectedCustomIDs.erase(id);
		else
			_selectedCustomIDs.insert(id);
	}
	updateSelectionUI();
	reloadRows();
}

// 0x61c940: more than one entry, or a folder with something in it, asks first
void SFXBrowser::onDeleteSelected()
{
	if (_selectedCustomIDs.empty())
		return;
	auto mdm = MusicDownloadManager::getInstance();
	int count = 0;
	bool fullFolder = false;
	for (int id : _selectedCustomIDs)
		if (const SFXInfo* o = id > 0 ? mdm->getCustomSFX(id) : nullptr)
		{
			++count;
			if (o->folder && !o->children.empty())
				fullFolder = true;
		}
	if (count == 0)
	{
		_selectedCustomIDs.clear();
		updateSelectionUI();
	}
	else if (count > 1 || fullFolder)
	{
		auto alert = AlertLayer::create("Delete SFX", fmt::sprintf("Delete <cr>%i</c> selected?", count), "Cancel", "Delete", 300.f,
										nullptr, [this](Node*) { deleteSelected(); });
		alert->setTag(10);
		alert->show();
	}
	else
		deleteSelected();
}

// 0x61cbc0
void SFXBrowser::deleteSelected()
{
	auto mdm = MusicDownloadManager::getInstance();
	const SFXInfo* shown = _searchResult ? _searchResult->folder() : nullptr;
	const int shownID = shown ? shown->customID : 0;
	const int shownParent = shown ? shown->folderID : 0;
	const std::set<int> ids = _selectedCustomIDs;
	for (int id : ids) mdm->deleteCustomSFX(id);
	_selectedCustomIDs.clear();
	if (_field400 > 0 && !mdm->getCustomSFX(_field400))
		_field400 = 0;
	if (_searchResult && _searchResult->view == 4 && shown && !mdm->getCustomSFX(shownID))
	{
		// the shown folder went: its parent folder, else the root
		const SFXInfo* f = shownParent > 0 ? mdm->getCustomSFXFolder(shownParent) : nullptr;
		_searchResult->setFolder(f ? f : mdm->customSFXRoot());
		_searchResult->page = 0;
	}
	scheduleRebuild();
}

namespace
{
	// SFXSettingsPopup (GJOptionsLayer: SetupTriggerPopup 400 x 110, row spacing 36, label scale 0.4, label width 130)
	class SFXSettingsPopup : public SetupTriggerPopup
	{
	public:
		static SFXSettingsPopup* create(SFXBrowser* browser)
		{
			auto* r = new SFXSettingsPopup();
			r->autorelease();
			r->init(browser);
			return r;
		}

		// 0x61f6f0
		void onClose() override
		{
			if (_changed && _browser)
				_browser->settingsChanged();
			SetupTriggerPopup::onClose();
		}

	private:
		// GJOptionsLayer::init 0x39ac30
		void init(SFXBrowser* browser)
		{
			_browser = browser;
			initPopup(400.f, 110.f, 1);
			const Size win = Director::getInstance()->getVisibleSize();
			auto menu = GDMenu::create();
			_buttonMenu = menu;
			_mainLayer->addChild(menu, 10);
			menu->setPosition(Vec2(win.width * 0.5f, win.height * 0.5f));
			// SFXSettingsPopup::setupOptions
			addGVToggle(win, "Search Folders", "0147", "Search also matches <cy>folder</c> names and lists every sound inside a matching folder.");
			auto closeSprite = Sprite::createWithSpriteFrameName("GJ_closeBtn_001.png");
			closeSprite->setScale(0.8f);
			auto closeBtn = MenuItemSpriteExtra::create(closeSprite, [this](Node*) { onClose(); });
			fitItemToScaledSprite(closeBtn);
			closeBtn->setSizeMult(1.5f);
			menu->addChild(closeBtn);
			closeBtn->setPosition(menu->convertToNodeSpace(Vec2((win.width * 0.5f - _width * 0.5f) + 3.f, (_height * 0.5f + win.height * 0.5f) - 3.f)));
			// the page arrows: one page, both hidden by goToPage(0)
			_disableTextDelegate = false;
		}

		// GJOptionsLayer::addToggleInternal 0x39b1a0 / nextPosition 0x39b640 (the first slot of the first page)
		void addGVToggle(const Size& win, const char* label, const char* gv, const char* info)
		{
			const Vec2 pos(win.width * 0.5f - 160.f, _height * 0.5f + win.height * 0.5f - 60.f);
			const std::string key = gv;
			auto toggler = createToggleButton(label, [this, key](MenuItemToggler*) {
				// onToggle 0x39c170, then didToggleGV
				GameManager::getInstance()->toggleGameVariable(key.c_str());
				_changed = true;
			}, GameManager::getInstance()->getGameVariable(gv), _buttonMenu, pos, _mainLayer, 0.8f, 0.4f, 130.f, Vec2(8.f, 0.f), "bigFont.fnt", false);
			toggler->setTag(std::atoi(gv));
			toggler->setSizeMult(1.f);
			const std::string text = info;
			auto icon = Sprite::createWithSpriteFrameName("GJ_infoIcon_001.png");
			icon->setScale(0.5f);
			// onInfo 0x39c280
			auto infoBtn = MenuItemSpriteExtra::create(icon, [text](Node*) { AlertLayer::create("Info", text, "OK", 300.f, nullptr)->show(); });
			fitItemToScaledSprite(infoBtn);
			infoBtn->setSizeMult(2.f);
			_buttonMenu->addChild(infoBtn);
			infoBtn->setPosition(toggler->getPosition() + Vec2(-18.f, 16.f));
		}

		SFXBrowser* _browser = nullptr;   // +0x470
		bool _changed = false;            // +0x478
	};
}

// 0x61f560
void SFXBrowser::onSettings()
{
	SFXSettingsPopup::create(this)->show();
}

void SFXBrowser::settingsChanged()
{
	if (_searchResult && !_searchResult->query.empty())
	{
		_searchResult->page = 0;
		scheduleRebuild();
	}
}

bool SFXBrowser::inCustomSFXTree() const
{
	return _searchResult && _searchResult->view == 4;
}

bool SFXBrowser::showsSFXInfoButton() const
{
	return _searchResult && _searchResult->view != 0 && _searchResult->view != 4;
}

// 0x61f210
void SFXBrowser::onSorting()
{
	auto layer = SelectSFXSortLayer::create(_sortType);
	layer->_delegate = this;
	layer->show();
}

// 0x61f260: a new sort type rebuilds on the next frame
void SFXBrowser::sortSelectClosed(SelectSFXSortLayer* layer)
{
	if (layer->_sortType == _sortType)
		return;
	_sortType = layer->_sortType;
	if (_searchResult)
		_searchResult->page = 0;
	scheduleOnce([this](float) { rebuildContent(); }, 0.f, "od_sfxRebuild");
}

// 0x61f2a0
void SFXBrowser::onToggleCompactMode()
{
	auto gm = GameManager::getInstance();
	gm->setGameVariable("0148", !gm->getGameVariable("0148"));
	_compactMode = gm->getGameVariable("0148");
	_cellAmount = _compactMode ? 40 : 20;
	if (!_searchResult)
		return;
	_searchResult->page = 0;
	setupList(_searchResult);
}

void SFXBrowser::setSearchActive(bool active)
{
	_searchActive = active;
	_findButton->setSpriteFrame(active ? "gj_findBtnOff_001.png" : "gj_findBtn_001.png");
	_searchBG->setVisible(active);
	_searchInput->setVisible(active);
	_searchInput->setTouchEnabled(active);
	for (Node* n : _searchControls) n->setVisible(active);
}

// 0x61f340
void SFXBrowser::onToggleSearch()
{
	if (!_searchResult)
		return;
	setSearchActive(!_searchActive);
	if (_searchActive)
	{
		_searchInput->setString(_searchResult->query);
		_searchInput->attach();
	}
	else
	{
		_searchInput->detach();
		_searchInput->setString("");
		_searchResult->query.clear();
		_searchResult->page = 0;
		_searchResult->updateObjects(_sortType);
	}
	setupList(_searchResult);
}

// 0x61f760
void SFXBrowser::onClearSearchText()
{
	_searchInput->setString("");
}

// 0x61f7a0
void SFXBrowser::textChanged()
{
	if (!_searchActive || !_searchResult || _searchInput->getString() == _searchResult->query)
		return;
	_searchResult->query = _searchInput->getString();
	_searchResult->page = 0;
	_searchResult->updateObjects(_sortType);
	setupList(_searchResult);
}

// 0x620830: the view, folder, page, search and sort stay for the next browser
void SFXBrowser::onClose()
{
	if (_searchResult)
	{
		auto& saved = savedState();
		if (const SFXInfo* f = _searchResult->folder())
		{
			if (_searchResult->view == 4)
				_savedCustomFolderID = f->customID;
			else if (_searchResult->view == 0)
				_savedLibraryFolderID = f->id;
		}
		saved.folderID = _savedLibraryFolderID;
		saved.customFolderID = _savedCustomFolderID;
		saved.page = _searchResult->page;
		saved.search = _searchActive ? _searchInput->getString() : _searchResult->query;
		saved.sortType = _sortType;
		saved.saved = true;
		saved.lastFolderView = _lastFolderView;
		saved.view = _searchResult->view;
	}
	_searchInput->onTextChanged = nullptr;
	_searchInput->detach();
	if (_delegate)
		_delegate->sfxBrowserClosed(this);
	close();
}
