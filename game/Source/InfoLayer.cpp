#include "InfoLayer.h"

#include <fmt/format.h>

#include "AlertLayer.h"
#include "ShareCommentLayer.h"
#include "CommentCell.h"
#include "ButtonSprite.h"
#include "GDMenu.h"
#include "GJGameLevel.h"
#include "GJSearchObject.h"
#include "GJUserScore.h"
#include "GameManager.h"
#include "LevelBrowserLayer.h"
#include "LoadingCircle.h"
#include "MenuItemSpriteExtra.h"
#include "OnlineCells.h"
#include "OnlineUI.h"
#include "ProfilePage.h"
#include "SimplePlayer.h"
#include "TextArea.h"
#include "EmoteText.h"
#include "axmol/2d/ActionInstant.h"
#include "axmol/2d/ActionInterval.h"
#include "axmol/2d/Label.h"
#include "axmol/2d/Layer.h"
#include "axmol/2d/Sprite.h"
#include "axmol/2d/Transition.h"
#include "axmol/base/Director.h"
#include "axmol/platform/Device.h"
#include "axmol/ui/ListView.h"
#include "axmol/ui/Scale9Sprite.h"
#include "external/base64.h"
#include "GameToolbox/conv.h"
#include "GameToolbox/network.h"
#include "GameToolbox/getTextureString.h"
#include "GameToolbox/nodes.h"

USING_NS_AX;

// -------------------------------------------------------------------------------------------------
// CommentCell (loadFromComment :134307-135228, updateBGColor :135267)


// -------------------------------------------------------------------------------------------------

InfoLayer* InfoLayer::create(GJGameLevel* level)
{
	return create(level, nullptr, nullptr);
}

InfoLayer* InfoLayer::create(GJGameLevel* level, const GJUserScore* score, const std::shared_ptr<GJLevelList>& list)
{
	auto ret = new (std::nothrow) InfoLayer();
	if (ret && ret->init(level, const_cast<GJUserScore*>(score), list.get(), nullptr))
	{
		ret->autorelease();
		return ret;
	}
	AX_SAFE_DELETE(ret);
	return nullptr;
}

InfoLayer::~InfoLayer()
{
	auto glm = GameLevelManager::getInstance();
	if (glm->_commentDelegate == this)
		glm->_commentDelegate = nullptr;
	if (glm->_commentUploadDelegate == static_cast<GameLevelManager::CommentUploadDelegate*>(this))
		glm->_commentUploadDelegate = nullptr;
}

void InfoLayer::close()
{
	auto glm = GameLevelManager::getInstance();
	if (glm->_commentDelegate == this)
		glm->_commentDelegate = nullptr;
	PopupLayer::close();
}

// 0x3cfe30: comments are off while a parental option is on - gv 0218, 0219 or 0075; a comment history also with 0076
bool InfoLayer::commentsDisabled() const
{
	auto* gm = GameManager::getInstance();
	if (gm->getGameVariable("0218") || gm->getGameVariable("0219") || gm->getGameVariable("0075"))
		return true;
	return _score != nullptr && gm->getGameVariable("0076");
}
// setupCommentsBrowser / init (0x3d1af0 / 0x3cdd50): extended = gv 0089 unless comments are off; a comment history always
bool InfoLayer::isExtended() const
{
	return (GameManager::getInstance()->getGameVariable("0089") && !commentsDisabled()) || _score != nullptr;
}
bool InfoLayer::isSmall() const { return GameManager::getInstance()->getGameVariable("0088"); }

// 0x3cff60
int InfoLayer::commentTargetID() const
{
	if (_score)
		return _score->_userID;
	if (_levelList)
		return -_levelList->listID;
	return _level ? _level->_levelID : 0;
}

bool InfoLayer::init(GJGameLevel* level)
{
	return init(level, nullptr, nullptr);
}

bool InfoLayer::init(GJGameLevel* level, GJUserScore* score, GJLevelList* list, GJEditorSoundConfig* soundConfig)
{
	(void)soundConfig;
	if (!score && !list)
		return init(level);
	std::shared_ptr<GJLevelList> held;
	if (list)
	{
		list->retain();
		held = std::shared_ptr<GJLevelList>(list, [](GJLevelList* l) { l->release(); });
	}
	return init(level, score, held);
}

// InfoLayer::init (2.2091 0x3cdd50): the children in GD's order on each parent
bool InfoLayer::init(GJGameLevel* level, const GJUserScore* score, const std::shared_ptr<GJLevelList>& list)
{
	if (!PopupLayer::init())
		return false;
	if (score)
	{
		_score = ax::RefPtr<GJUserScore>(const_cast<GJUserScore*>(score));   // GD m_score: the score itself, retained
		_mode = 1;
	}
	else if (list)
	{
		_levelList = list;
		_mode = 2;
	}
	else
	{
		_level = level;
		_mode = 0;
	}
	auto gm = GameManager::getInstance();
	const bool disabled = commentsDisabled();
	const bool ext = isExtended();
	const float rowY = ext ? -4.f : -53.f;
	GameLevelManager::getInstance()->_commentUploadDelegate = this;
	const Size win = Director::getInstance()->getCanvasSize();
	const float hw = win.width * 0.5f, hh = win.height * 0.5f;
	const std::string bigFont = GameToolbox::getTextureString("bigFont.fnt");
	const std::string goldFont = GameToolbox::getTextureString("goldFont.fnt");

	auto panel = ui::Scale9Sprite::create(GameToolbox::getTextureString("GJ_square01.png"), Rect(0, 0, 80, 80));
	panel->setContentSize({440.f, 290.f});
	_mainLayer->addChild(panel, -1);
	panel->setPosition({hw, hh});
	auto menu = GDMenu::create();
	_buttonMenu = menu;
	// InfoLayer::init 0x3cdd50: m_buttonMenu stays at the centre; its children are relative to it
	_mainLayer->addChild(menu, 10);
	const Vec2 mc = menu->getPosition();

	if (_score)
	{
		// the comment history's title (0x3d2c40): "<name>'s comments", 180 wide at most 0.55
		auto title = Label::createWithBMFont(bigFont, "");
		title->setPosition({hw, hh + 145.f - 16.f});
		_mainLayer->addChild(title);
		title->setString(fmt::format("{}'s comments", _score->_userName));
		GameToolbox::limitLabelWidth(title, 180.f, 0.55f, 0.f);
	}
	else
	{
		const GJLevelList* lst = _levelList.get();
		GJGameLevel* lvl = _level;

		// title + "By" (a list: its name, creator and account)
		const float nameWidth = ext ? 150.f : 300.f;
		auto title = Label::createWithBMFont(bigFont, lst ? lst->name : lvl->_levelName);
		title->setPosition({hw, hh + 145.f - (ext ? 16.f : 20.f)});
		GameToolbox::limitLabelWidth(title, nameWidth, ext ? 0.6f : 1.f, 0.f);
		int accountID = lst ? lst->accountID : lvl->_accountID;
		std::string creator = lst ? lst->userName : lvl->_levelCreator;
		if (!lst && lvl->_levelType == 1)   // main levels
		{
			creator = "RobTop";
			accountID = 71;
		}
		auto by = Label::createWithBMFont(goldFont, "By " + creator);
		Vec2 byPos{hw, title->getPositionY() - 26.f};
		if (ext)
		{
			GameToolbox::limitLabelWidth(by, nameWidth, 0.5f, 0.f);
			const float tw = title->getContentSize().width * title->getScale();
			const float bw = by->getContentSize().width * by->getScale();
			title->setPositionX(hw - (tw + bw + 15.f) * 0.5f + tw * 0.5f);
			byPos = title->getPosition() + Vec2(tw * 0.5f + bw * 0.5f + 15.f, 0.f);
		}
		else
			GameToolbox::limitLabelWidth(by, nameWidth, 0.8f, 0.f);
		_mainLayer->addChild(title, 20);
		auto byBtn = OnlineUI::item(by, [accountID](Node*) {
			if (accountID > 0) ProfilePage::create(accountID, false)->show();
		});
		menu->addChild(byBtn);
		byBtn->setPosition(byPos - mc);
		if (accountID == 0)
		{
			by->setColor({90, 255, 255});
			byBtn->setEnabled(false);
		}

		if (!ext)
		{
			// description
			auto descBg = ui::Scale9Sprite::create(GameToolbox::getTextureString("square02b_001.png"), Rect(0, 0, 80, 80));
			descBg->setContentSize({340.f, 55.f});
			_mainLayer->addChild(descBg, -1);
			descBg->setPosition({hw, hh + 52.f});
			descBg->setColor({130, 64, 33});
			std::string desc = "(No description provided)";
			const std::string& rawDesc = lst ? lst->description : lvl->_description;
			if (!rawDesc.empty())
			{
				std::string b64 = rawDesc;
				std::replace(b64.begin(), b64.end(), '_', '/');
				std::replace(b64.begin(), b64.end(), '-', '+');
				std::string decoded = base64_decode(b64);
				if (!decoded.empty()) desc = decoded;
			}
			const int M = lst ? 280 : 180;
			// the length counts each of the first 5 emotes as one character (0x7fc10)
			const int L = std::min(EmoteText::visibleLength(desc, 5), M);
			const float scale = L <= 70 ? 1.f : ((float)(180 - L) / M) * 0.3f + 0.7f;
			auto area = TextArea::create(desc, "chatFont.fnt", 1.f, 324.5f / scale, {0.5f, 0.5f}, 20.f, true, 5);
			_mainLayer->addChild(area);
			area->setPosition({hw, hh + 53.f});
			area->setScale(scale);
		}

		// version / ID (setupLevelInfo 0x3d0110), extended or not
		const int id = lst ? lst->listID : lvl->_levelID;
		auto version = Label::createWithBMFont(goldFont, fmt::format("Version: {}", lst ? lst->version : lvl->_version));
		_mainLayer->addChild(version, 2);
		auto idMenu = GDMenu::create();
		_mainLayer->addChild(idMenu, 2);
		auto idLabel = Label::createWithBMFont(goldFont, id ? fmt::format("ID: {}", id) : "ID: na");
		version->setPosition({hw - 50.f, hh - 131.f});
		version->setScale(0.6f);
		idLabel->setScale(0.6f);
		auto idBtn = OnlineUI::item(idLabel, [this, id](Node*) {
			Device::setClipboardText(std::to_string(std::abs(id)));
			auto toast = Label::createWithBMFont(GameToolbox::getTextureString("goldFont.fnt"), "Copied to clipboard");
			const Size w2 = Director::getInstance()->getCanvasSize();
			toast->setPosition({w2.width * 0.5f, w2.height * 0.5f});
			toast->setScale(0.6f);
			_mainLayer->addChild(toast, 100);
			toast->runAction(Sequence::create(DelayTime::create(0.5f), FadeOut::create(0.5f), RemoveSelf::create(), nullptr));
		});
		idMenu->addChild(idBtn);
		idBtn->setPosition(Vec2::zero);
		idMenu->setPosition({hw + 50.f, hh - 131.f});

		// Original: a copied level, unless parental gv 0218 / 0219 / 0077 or it is its own original
		if (!ext && lvl && lvl->_copiedID != 0 && !gm->getGameVariable("0218") && !gm->getGameVariable("0219")
			&& !gm->getGameVariable("0077") && lvl->_copiedID != lvl->_levelID)
		{
			auto origSpr = ButtonSprite::create("Original", 220, 0, 0.45f, false, bigFont, GameToolbox::getTextureString("GJ_button_01.png"), 25.f);
			origSpr->setScale(0.8f);
			const int orig = lvl->_copiedID;
			auto orig_ = OnlineUI::item(origSpr, [this, orig](Node*) {
				close();
				Director::getInstance()->pushScene(TransitionFade::create(0.5f,
					LevelBrowserLayer::scene(GJSearchObject::create(kGJSearchTypeSearch, std::to_string(orig)))));
			});
			menu->addChild(orig_);
			orig_->setSizeMult(1.2f);
			orig_->setPosition(byBtn->getPosition() + Vec2(by->getContentSize().width * 0.5f * by->getScale() + 70.f, 0.f));
		}

		// comment / report (a list's report popup, 0x3d04a0 -> 0xbf8e0, is not ported)
		auto commentBtn = OnlineUI::item("GJ_chatBtn_001.png", [this](Node*) { onComment(); });
		commentBtn->setSizeMult(1.5f);
		menu->addChild(commentBtn);
		commentBtn->setPosition({220.f - 10.f, -145.f + 10.f});
		auto reportBtn = OnlineUI::item("GJ_reportBtn_001.png", nullptr);
		reportBtn->setSizeMult(1.5f);
		menu->addChild(reportBtn);
		reportBtn->setPosition({-220.f + 10.f, -145.f + 10.f});
		if (disabled)
		{
			commentBtn->setVisible(false);
			commentBtn->setEnabled(false);
		}
		if (lvl)
		{
			auto refreshReport = [reportBtn, this]() {
				const bool reported = GameLevelManager::getInstance()->hasReportedLevel(_level->_levelID);
				reportBtn->getSprite()->setColor(reported ? Color32(75, 75, 75) : Color32(255, 255, 255));
				reportBtn->setEnabled(!reported);
			};
			reportBtn->setCallback([this, refreshReport](Node*) {
				auto alert = AlertLayer::create("Report Level", "Do you want to <cr>report</c> this level?", "NO", "YES", 300.f, nullptr, nullptr);
				alert->setBtn2Callback([this, alert, refreshReport](Node*) {
					alert->close();
					GameLevelManager::getInstance()->reportLevel(_level->_levelID);
					refreshReport();
				});
				alert->show();
			});
			refreshReport();
		}
	}

	// close
	auto closeBtn = OnlineUI::item("GJ_closeBtn_001.png", [this](Node*) { close(); });
	menu->addChild(closeBtn);
	closeBtn->setSizeMult(1.6f);
	closeBtn->setPosition({-220.f + 10.f, 145.f - 10.f});

	// LoadingCircle::show (0x78970): added to the main layer at z 105
	_loading = LoadingCircle::create();
	_mainLayer->addChild(_loading, 105);
	_loading->setVisible(false);
	if (_loading->getCircle()) _loading->getCircle()->setPosition({hw, hh + rowY});

	// page arrows: their own menu, at -53 in both modes
	auto pageMenu = GDMenu::create();
	_mainLayer->addChild(pageMenu, 10);   // stays at the centre (0x3cdd50)
	auto prevSpr = Sprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
	prevSpr->setScale(0.8f);
	_prevBtn = OnlineUI::item(prevSpr, [this](Node*) { loadPage(_page - 1, false); });
	pageMenu->addChild(_prevBtn);
	_prevBtn->setPosition({-195.f, -53.f});
	_prevBtn->setSizeMult(2.f);
	auto nextSpr = Sprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
	nextSpr->setFlippedX(true);
	nextSpr->setScale(0.8f);
	_nextBtn = OnlineUI::item(nextSpr, [this](Node*) { loadPage(_page + 1, false); });
	pageMenu->addChild(_nextBtn);
	_nextBtn->setPosition({195.f, -53.f});
	_nextBtn->setSizeMult(2.f);
	_prevBtn->setVisible(false);
	_nextBtn->setVisible(false);

	_pageLabel = Label::createWithBMFont(goldFont, " ");
	_mainLayer->addChild(_pageLabel, 10);
	_pageLabel->setPosition({OnlineUI::screenRight() - 7.f, OnlineUI::screenTop() - 2.f});
	_pageLabel->setAnchorPoint({1.f, 1.f});
	_pageLabel->setScale(0.4f);

	// mode toggles (getSpriteButton 0x3cffc0: a 32 x 32 ButtonSprite, the item scaled 0.7)
	auto toggles = GDMenu::create();
	_mainLayer->addChild(toggles, 10);
	auto iconBtn = [&](const char* frame, Vec2 offset, std::function<void(Node*)> cb) {
		auto icon = Sprite::createWithSpriteFrameName(frame);
		auto spr = ButtonSprite::create(icon, 32, 0, 32.f, 1.f, false, GameToolbox::getTextureString("GJ_button_01.png"), false);
		spr->setSpriteOffset(offset);
		spr->updateSpriteBGSize();
		auto item = OnlineUI::item(spr, cb);
		item->useGDItemScale();
		item->Node::setScale(0.7f);
		item->m_fUnselectedScale = 0.7f;
		item->m_fSelectedScale = 0.7f * item->m_fScaleMult;
		toggles->addChild(item);
		return item;
	};
	_likesBtn = iconBtn("GJ_likesIcon_001.png", {0.f, -0.5f}, [this](Node*) {
		GameManager::getInstance()->setGameVariable("0069", true);
		updateCommentModeButtons();
		loadPage(0, false);
	});
	_timeBtn = iconBtn("GJ_timeIcon_001.png", {0.f, -1.f}, [this](Node*) {
		GameManager::getInstance()->setGameVariable("0069", false);
		updateCommentModeButtons();
		loadPage(0, false);
	});
	if (!disabled)
	{
		if (!_score)
		{
			auto extBtn = iconBtn("GJ_extendedIcon_001.png", {0.f, -1.f}, [this](Node*) {
				GameManager::getInstance()->toggleGameVariable("0089");
				reloadWindow();
			});
			static_cast<ButtonSprite*>(extBtn->getSprite())->updateBGImage(GameToolbox::getTextureString(ext ? "GJ_button_02.png" : "GJ_button_01.png"));
		}
		// 0x3d25b0
		auto smallBtn = iconBtn("GJ_smallModeIcon_001.png", {0.f, -1.5f}, [this](Node*) {
			GameManager::getInstance()->toggleGameVariable("0088");
			GameLevelManager::getInstance()->resetCommentTimersForLevelID(commentTargetID(), _mode);
			reloadWindow();
		});
		static_cast<ButtonSprite*>(smallBtn->getSprite())->updateBGImage(GameToolbox::getTextureString(isSmall() ? "GJ_button_02.png" : "GJ_button_01.png"));
	}
	updateCommentModeButtons();
	toggles->setPosition({hw - 195.f, hh + 145.f - 110.f});
	toggles->alignItemsVerticallyWithPadding(4.f);

	// Load Comments
	auto loadSpr = ButtonSprite::create("Load Comments", 220, 0, 0.6f, false, bigFont, GameToolbox::getTextureString("GJ_button_01.png"), 25.f);
	_loadBtn = OnlineUI::item(loadSpr, [this](Node*) { loadPage(0, false); });
	menu->addChild(_loadBtn);
	_loadBtn->setSizeMult(2.f);
	_loadBtn->setPosition({0.f, rowY});

	_noComments = Label::createWithBMFont(goldFont, "No comments");
	_mainLayer->addChild(_noComments, 10);
	_noComments->setPosition({hw, hh + rowY});
	_noComments->setScale(0.8f);
	_noComments->setVisible(false);

	// a cached page (or a rebuilt window) loads at once; otherwise, and with comments off, the empty list
	const int sort = gm->getGameVariable("0069") ? 1 : 0;
	if (!disabled && (GameLevelManager::getInstance()->getStoredLevelComments(GameLevelManager::getCommentKey(commentTargetID(), 0, sort, _mode))
		|| gm->getGameVariable("0090")))
		loadPage(0, false);
	else
		setupCommentsBrowser(nullptr);

	// info (not on a comment history) / refresh
	if (!_score)
	{
		auto info = OnlineUI::item("GJ_infoIcon_001.png", [this](Node*) { onLevelInfo(); });
		info->setSizeMult(2.f);
		menu->addChild(info);
		info->setPosition({220.f - 17.f, 145.f - 17.f});
	}
	auto refreshSpr = Sprite::createWithSpriteFrameName("GJ_updateBtn_001.png");
	refreshSpr->setScale(0.6f);
	_refreshBtn = OnlineUI::item(refreshSpr, [this](Node*) { onRefreshComments(); });
	_refreshBtn->setSizeMult(1.5f);
	menu->addChild(_refreshBtn);
	_refreshBtn->setPosition({195.f, 0.f});

	if (disabled)
	{
		_refreshBtn->setVisible(false);
		_refreshBtn->setEnabled(false);
		_noComments->setVisible(false);
		_loadBtn->setVisible(false);
		_likesBtn->setVisible(false);
		_likesBtn->setEnabled(false);
		_timeBtn->setVisible(false);
		_timeBtn->setEnabled(false);
	}
	return true;
}

// updateCommentModeButtons (0x3d2a70): the active sort's button is highlighted and disabled
void InfoLayer::updateCommentModeButtons()
{
	const bool likes = GameManager::getInstance()->getGameVariable("0069");
	static_cast<ButtonSprite*>(_likesBtn->getSprite())->updateBGImage(GameToolbox::getTextureString(likes ? "GJ_button_02.png" : "GJ_button_01.png"));
	static_cast<ButtonSprite*>(_timeBtn->getSprite())->updateBGImage(GameToolbox::getTextureString(likes ? "GJ_button_01.png" : "GJ_button_02.png"));
	_likesBtn->setEnabled(!likes);
	_timeBtn->setEnabled(likes);
}

// onRefreshComments (0x3d0330): at most once per 5 s ("upd_comments"); the cached pages are dropped and page 0 reloaded
void InfoLayer::onRefreshComments()
{
	auto glm = GameLevelManager::getInstance();
	const int left = glm->getTimeLeft("upd_comments", 5.f);
	if (left >= 1 && left <= 5)
		return;
	glm->makeTimeStamp("upd_comments");
	glm->resetCommentTimersForLevelID(commentTargetID(), _mode);
	loadPage(0, true);
}

// reloadWindow (0x3d2740): the same popup rebuilt in place
void InfoLayer::reloadWindow()
{
	auto parent = getParent();
	if (!parent)
		return;
	const int z = getLocalZOrder();
	auto gm = GameManager::getInstance();
	gm->setGameVariable("0090", true);
	auto fresh = InfoLayer::create(_level, _score.get(), _levelList);
	gm->setGameVariable("0090", false);
	fresh->setOpacity(getOpacity());
	parent->addChild(fresh, z);
	auto glm = GameLevelManager::getInstance();
	if (glm->_commentDelegate == this) glm->_commentDelegate = fresh;
	removeFromParent();
}

// setupCommentsBrowser (0x3d1af0); on a list the cells know whether the viewer owns it (comment +0x1ca)
void InfoLayer::setupCommentsBrowser(const std::vector<ax::RefPtr<GJComment>>* comments)
{
	if (_list)
		_list->removeFromParent();
	_list = nullptr;
	const Size win = Director::getInstance()->getCanvasSize();
	const bool ext = isExtended();
	const float h = ext ? 234.f : 140.f;
	ui::ListView* view = nullptr;
	if (comments)
	{
		view = ui::ListView::create();
		view->setDirection(ui::ScrollView::Direction::VERTICAL);
		view->setBounceEnabled(true);
		view->setScrollBarEnabled(false);
		view->setClippingEnabled(true);
		view->setClippingType(ui::Layout::ClippingType::SCISSOR);
		view->setContentSize({340.f, h});   // CustomListView::create(.., height, width 340, .., type 6)
		const bool small = isSmall();
		const float cellH = CommentCell::cellHeight(small);
		const bool listOwner = _levelList && _levelList->accountID > 0 && _levelList->accountID == GameToolbox::accountID();
		int row = 0;
		for (const auto& c : *comments)
		{
			CommentCell::Options opts;
			opts.level = _level;
			opts.listOwner = listOwner;
			opts.small = small;
			opts.row = row++;
			view->pushBackCustomItem(CommentCell::create(c.get(), opts, 340.f));
		}
		if (comments->size() * cellH <= h)
			view->setBounceEnabled(false);
	}
	_list = CommentCell::createListLayer(view, {191, 114, 62, 255}, 340.f, h);   // GJCommentListLayer::create(.., 0xff3e72bf, 340, h)
	_mainLayer->addChild(_list);
	_list->setPosition({(win.width - 340.f) * 0.5f, (ext ? -4.f : -53.f) + (win.height - h) * 0.5f});   // 2.2081 0x2be8c0
}

// loadPage (0x3d1560): key "comment_<id>_<page>_<sort>_<mode>"; the right arrow shows while the page is cached
void InfoLayer::loadPage(int page, bool force)
{
	page = std::max(0, page);
	auto glm = GameLevelManager::getInstance();
	_loadBtn->setVisible(false);
	const int sort = GameManager::getInstance()->getGameVariable("0069") ? 1 : 0;
	const int id = commentTargetID();
	_key = GameLevelManager::getCommentKey(id, page, sort, _mode);
	_loading->setVisible(true);
	_noComments->setVisible(false);
	_prevBtn->setVisible(page > 0);
	_nextBtn->setVisible(glm->getStoredLevelComments(_key) != nullptr);
	_page = page;
	if (auto stored = glm->getStoredLevelComments(_key))
	{
		loadCommentsFinished(*stored, _key);
		return;
	}
	if (!force)
		setupCommentsBrowser(nullptr);
	glm->_commentDelegate = this;
	glm->getLevelComments(id, page, _total, sort, _mode, isSmall());
	if (!force)
		_pageLabel->setString(" ");
}

// setupPageInfo (0x3d1ff0)
void InfoLayer::setupPageInfo(const GameLevelManager::PageInfo& info)
{
	_total = info.total;
	_offset = info.offset;
	_count = info.count;
	_prevBtn->setVisible(_offset != 0);
	_nextBtn->setVisible(_offset + _count < _total);
	_pageLabel->setString(fmt::format("{} to {} of {}", _offset + 1, std::min(_offset + _count, _total), _total));
}

void InfoLayer::loadCommentsFinished(const GameLevelManager::CommentResult& result, const std::string& key)
{
	if (key != _key)
		return;
	setupPageInfo(result.page);
	setupCommentsBrowser(&result.comments);
	_loading->setVisible(false);
	_noComments->setVisible(result.comments.empty());
}

void InfoLayer::loadCommentsFailed(const std::string& key)
{
	if (key != _key)
		return;
	_loading->setVisible(false);
	_noComments->setVisible(true);
}

// InfoLayer::onLevelInfo (0x3d0d00): the saved copy's info (daily store for a daily); an empty date reads "NA"; with
// extended comments (gv 0089) the description comes first and the alert is 380 wide, else 300
void InfoLayer::showLevelInfo(GJGameLevel* level)
{
	auto glm = GameLevelManager::getInstance();
	if (level)
	{
		GJGameLevel* saved = level->_dailyNumber > 0 ? glm->getSavedDailyLevel(level->_dailyNumber) : glm->getSavedLevel(level->_levelID);
		if (saved) level = saved;
	}
	const std::string uploaded = level->_uploadDate.empty() ? "NA" : level->_uploadDate;
	const std::string updated = level->_updateDate.empty() ? "NA" : level->_updateDate;
	std::string text;
	const bool desc = GameManager::getInstance()->getGameVariable("0089");
	if (desc)
	{
		std::string d = "(No description provided)";
		if (!level->_description.empty())
		{
			std::string b64 = level->_description;
			std::replace(b64.begin(), b64.end(), '_', '/');
			std::replace(b64.begin(), b64.end(), '-', '+');
			const std::string decoded = base64_decode(b64);
			if (!decoded.empty()) d = decoded.c_str();
		}
		text = d + "\n\n";
	}
	text += fmt::format("Uploaded: <cy>{} ago</c>\nUpdated: <cy>{} ago</c>", uploaded, updated);
	if (level->_starsRequested > 0)
		text += fmt::format("\n{} Requested: <cy>{}</c>", level->_length == 5 ? "Moons" : "Stars", level->_starsRequested);
	if (level->_copiedID != 0)
		text += fmt::format("\nOriginal: <cy>{}</c>", level->_copiedID);
	AlertLayer::create("Level Info", text, "OK", desc ? 380.f : 300.f, nullptr)->show();
}

// InfoLayer::onLevelInfo (0x3d0d00): a list's info (GJLevelList::showListInfo), else the level's
void InfoLayer::onLevelInfo()
{
	if (_levelList)
		OnlineCells::showListInfo(*_levelList);
	else
		showLevelInfo(_level);
}

// InfoLayer::onComment (0x3d0780): no account -> account popup; first time (gv 0012) -> "Comment Rules" (380 wide);
// "c_<id>" within 15 s -> "Too fast" (300); else ShareCommentLayer("Add Comment", 100, 0, id), +0x334 = a level's normal %.
// The moderator branches ("Mod Comment" / "Add Note", types 6-8, 140 characters) are not ported.
void InfoLayer::onComment()
{
	if (GameToolbox::accountID() <= 0)
	{
		AlertLayer::create("Account Needed", "You need to be <cg>logged in</c> to an <cl>account</c> to post <cg>comments</c>.",
			"OK", 380.f, nullptr)->show();
		return;
	}
	auto gm = GameManager::getInstance();
	if (!gm->getGameVariable("0012"))
	{
		gm->setGameVariable("0012", true);
		AlertLayer::create("Comment Rules",
			"1. Do <cr>not</c> spam.\n2. Do <cr>not</c> harass other players.\n3. Do <cr>not</c> post inappropriate or "
			"controversial content.\n4. Do <cr>not</c> try to bypass these rules.\n<cy>These rules and their enforcement are "
			"entirely at Moderators' discretion.</c>",
			"Next", 380.f, [this](Node*) { onComment(); })->show();
		return;
	}
	const int targetID = commentTargetID();
	const int left = GameLevelManager::getInstance()->getTimeLeft(fmt::format("c_{}", targetID), 15.f);
	if (left >= 1 && left <= 15)
	{
		AlertLayer::create("Too fast", fmt::format("Please wait {} seconds before posting a new comment!", left), "OK", 300.f,
			nullptr)->show();
		return;
	}
	auto layer = ShareCommentLayer::create("Add Comment", 100, 0, targetID, "");
	if (_level)
		layer->percentValue = _level->getNormalPercent();
	layer->show();
}

// commentUploadFinished (0x3d2340): our level / list's upload -> gv "0069" = 0, mode buttons, page 0 reloaded
void InfoLayer::commentUploadFinished(int id)
{
	if (_score || id != commentTargetID())
		return;
	GameManager::getInstance()->setGameVariable("0069", false);
	updateCommentModeButtons();
	loadPage(0, false);
}

// commentUploadFailed (0x3d2400): our level / list and the "-1" failure -> "Failed" (250 wide)
void InfoLayer::commentUploadFailed(int id, GameLevelManager::CommentError error)
{
	if (_score || id != commentTargetID() || error != GameLevelManager::CommentError::Failed)
		return;
	AlertLayer::create("Failed", "Comment upload failed. Please try again later.", "OK", 250.f, nullptr)->show();
}
