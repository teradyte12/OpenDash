#include "CommentCell.h"
#include "GJSocialManager.h"
#include "RatePopups.h"
#include <algorithm>
#include <fmt/format.h>
#include <new>
#include "AlertLayer.h"
#include "ButtonSprite.h"
#include "CommentOptionsPopup.h"
#include "EmoteSprite.h"
#include "EmoteText.h"
#include "GDMenu.h"
#include "GJGameLevel.h"
#include "GJSearchObject.h"
#include "GJUserScore.h"
#include "GameManager.h"
#include "LevelBrowserLayer.h"
#include "MenuItemSpriteExtra.h"
#include "OnlineUI.h"
#include "ProfilePage.h"
#include "axmol/2d/Label.h"
#include "axmol/2d/Layer.h"
#include "axmol/2d/Sprite.h"
#include "axmol/2d/SpriteFrameCache.h"
#include "axmol/2d/Transition.h"
#include "axmol/base/Director.h"
#include "axmol/ui/Scale9Sprite.h"
#include "GameToolbox/getTextureString.h"
#include "GameToolbox/nodes.h"
#include "GameToolbox/network.h"

using namespace ax;

// -------------------------------------------------------------------------------------------------
// CommentCell (2.209 0x150890..0x1539e0)

namespace
{
	// 0x70150: keeps the well-formed UTF-8 sequences and drops stray bytes and U+00A0
	std::string cleanText(const std::string& s)
	{
		std::string out;
		size_t i = 0;
		while (i < s.size())
		{
			const unsigned char c = (unsigned char)s[i];
			size_t n = 1;
			if ((c & 0xE0) == 0xC0) n = 2;
			else if ((c & 0xF0) == 0xE0) n = 3;
			else if ((c & 0xF8) == 0xF0) n = 4;
			else if (c >= 0x80) { ++i; continue; }
			if (i + n > s.size()) { ++i; continue; }
			bool ok = true;
			for (size_t k = 1; k < n; ++k)
				if (((unsigned char)s[i + k] & 0xC0) != 0x80) { ok = false; break; }
			if (!ok) { ++i; continue; }
			if (!(n == 2 && c == 0xC2 && (unsigned char)s[i + 1] == 0xA0))
				out.append(s, i, n);
			i += n;
		}
		return out;
	}
}


// GJCommentListLayer::init (0x39c590): the thin comment frame (GJ_commentTop / GJ_commentSide) around a list
LayerColor* CommentCell::createListLayer(Node* list, Color32 color, float w, float h)
{
	return createListLayer(list, color, w, h, false);
}

LayerColor* CommentCell::createListLayer(Node* list, Color32 color, float w, float h, bool blue)
{
	// GJCommentListLayer::create's last argument: the "2" frame pair
	const char* const topFrame = blue ? "GJ_commentTop2_001.png" : "GJ_commentTop_001.png";
	const char* const sideFrame = blue ? "GJ_commentSide2_001.png" : "GJ_commentSide_001.png";
	auto layer = LayerColor::create(color, w, h);
	auto bottom = Sprite::createWithSpriteFrameName(topFrame);
	bottom->setFlippedY(true);
	bottom->setPosition({w * 0.5f, 4.f});
	layer->addChild(bottom, 10);
	auto top = Sprite::createWithSpriteFrameName(topFrame);
	top->setPosition({w * 0.5f, h - 4.f});
	layer->addChild(top, 10);
	auto left = Sprite::createWithSpriteFrameName(sideFrame);
	left->setAnchorPoint({0.f, 0.f});
	layer->addChild(left, 9);
	left->setPosition({-7.f, 0.f});
	left->setScaleY((h - 5.f) / left->getContentSize().height);
	auto right = Sprite::createWithSpriteFrameName(sideFrame);
	right->setAnchorPoint({1.f, 0.f});
	layer->addChild(right, 9);
	right->setPosition({w + 7.f, 0.f});
	right->setScaleY(left->getScaleY());
	right->setFlippedX(true);
	if (list)
		layer->addChild(list, 6);
	return layer;
}

CommentCell* CommentCell::create(const GJComment& comment, const Options& options, float width)
{
	auto ret = new (std::nothrow) CommentCell();
	if (ret && ret->init(comment, options, width))
	{
		ret->autorelease();
		return ret;
	}
	AX_SAFE_DELETE(ret);
	return nullptr;
}

bool CommentCell::init(const GJComment& comment, const Options& options, float width)
{
	if (!Widget::init())
		return false;
	_comment = comment;
	_options = options;
	_width = width;
	// account posts sit in the profile list (2.209 CustomListView type 15 = 90 px), comments in types 6 (80) / 7-8 (36)
	_height = options.isAccountPost ? 90.f : cellHeight(options.small);
	setContentSize({_width, _height});
	// TableViewCell's background layer and m_mainLayer; loadFromComment rebuilds only the main layer's children
	const bool small = options.small;
	const Color32 bg = small ? ((options.row & 1) ? Color32(144, 79, 39) : Color32(156, 85, 42))
							 : ((options.row & 1) ? Color32(194, 114, 62) : Color32(161, 88, 44));
	addChild(LayerColor::create(Color32(bg.r, bg.g, bg.b, 255), _width, _height), -1);
	_layer = Layer::create();
	addChild(_layer);
	loadFromComment(&_comment);
	return true;
}

// CommentCell::loadFromComment (2.2091 0x151ea0): the comment is copied into the cell and the row is built from it
void CommentCell::loadFromComment(GJComment* comment)
{
	if (comment != &_comment)
		_comment = *comment;
	// m_accountComment: a post without a level, by an account
	_options.isAccountPost = _comment.levelID == 0 && _comment.accountID > 0;
	_layer->removeAllChildren();
	_likeIcon = nullptr;
	_likeLabel = nullptr;
	_ageLabel = nullptr;
	if (!_comment.commentDeleted)
		buildLayout(_width);
}

void CommentCell::buildLayout(float w)
{
	const float h = _height;
	const bool small = _options.small;
	const bool account = _options.isAccountPost;
	GJComment& c = _comment;
	GameLevelManager* glm = GameLevelManager::getInstance();

	// CCMenu::create: the menu sits at the window centre, its items are placed through world space
	auto menu = GDMenu::create();
	_layer->addChild(menu, 2);
	auto toMenu = [this, menu](Vec2 p) { return menu->convertToNodeSpace(_layer->convertToWorldSpace(p)); };

	// the name from the user cache (a profile post: the account's); a comment without an account takes the cached one
	c.userName = account ? glm->tryGetUsername(c.accountID) : glm->userNameForUserID(c.userID);
	if (!account && c.accountID == 0)
		c.accountID = glm->accountIDForUserID(c.userID);
	const int accountID = c.accountID;

	auto nameLabel = Label::createWithBMFont(GameToolbox::getTextureString("goldFont.fnt"), c.userName);
	if (small)
		GameToolbox::limitLabelWidth(nameLabel, 150.f, 0.5f, 0.f);
	else
		GameToolbox::limitLabelWidth(nameLabel, c.hasLevelID ? 100.f : 150.f, 0.7f, 0.f);
	const float nameW = nameLabel->getContentSize().width * nameLabel->getScale();

	float iconW = 0.f;
	if (!account)
	{
		if (c.user)
		{
			auto icon = OnlineUI::createPlayerIcon(c.user->_iconType, c.user->_iconID, c.user->_playerColor, c.user->_playerColor2, c.user->_special == 2);
			_layer->addChild(icon, 1);
			float s = small ? 0.45f : 0.6f;   // (compact 0.75 : 1) x 0.6
			Vec2 pos{20.f, h - (small ? 11.f : 19.5f)};
			if (c.user->_iconType == kIconTypeWave) { s *= 1.15f; pos.x += 1.f; }
			else if (c.user->_iconType == kIconTypeSpider || c.user->_iconType == kIconTypeShip) s *= 0.9f;
			else if (c.user->_iconType == kIconTypeUfo) s *= 0.95f;
			icon->setScale(s);
			icon->setPosition(pos);
			iconW = 26.f;
		}

		// the friend icon (comment +0x1c4) and the elder badge (modBadge 2 only) follow the name at
		// nameW + iconW + 10 + (12, compact 8); each moves the percent right
		const float afterName = nameW + (iconW + 10.f) + (small ? 8.f : 12.f);
		const float rowY = h - (small ? 11.5f : 19.5f);
		float advance = 0.f;
		if (c.isFriend)
		{
			auto friends = Sprite::createWithSpriteFrameName("GJ_sFriendsIcon_001.png");
			friends->setScale(small ? 0.66f : 0.9f);
			_layer->addChild(friends, 10);
			friends->setPosition({afterName, rowY});
			advance = small ? 15.f : 20.f;
		}
		if (c.modBadge == 2)
		{
			auto badge = Sprite::createWithSpriteFrameName("modBadge_02_001.png");
			badge->setScale(small ? 0.55f : 0.75f);
			_layer->addChild(badge, 10);
			badge->setPosition({advance + afterName, rowY});
			advance += small ? 15.f : 22.f;
		}
		if (c.percent > 0)
		{
			auto pct = Label::createWithBMFont(GameToolbox::getTextureString("chatFont.fnt"), fmt::format("{}%", c.percent));
			_layer->addChild(pct);
			pct->setAnchorPoint({0.f, 0.5f});
			pct->setScale((small ? 0.8f : 1.f) * 0.6f);
			pct->setColor({0, 0, 0});   // 0x702f60
			pct->setOpacity(150);
			pct->setPosition({nameW + ((iconW + 10.f) + advance) + 4.f, rowY});
		}
	}

	// the name: a plain label without an account, on a profile post or in a comment history; else a profile button
	const float nameY = h - (small ? 10.f : 18.f);
	if (accountID == 0 || account || c.hasLevelID)
	{
		_layer->addChild(nameLabel);
		nameLabel->setAnchorPoint({0.f, 0.5f});
		nameLabel->setPosition({iconW + 10.f, nameY});
		if (!account && accountID <= 0)
			nameLabel->setColor({90, 255, 255});
	}
	else
	{
		auto nameBtn = OnlineUI::item(nameLabel, [this](Node*) { onViewProfile(); });
		menu->addChild(nameBtn);
		nameBtn->setPosition(toMenu({nameW * 0.5f + (iconW + 10.f), nameY}));
	}

	buildText(w, h);

	// comment history: the level's id as a button (a list: GJ_button_03, audio: GJ_button_05), hidden while playing
	// or editing. The tap (0x1550d0) searches the id; an audio comment's sound browser is not ported
	GameManager* gm = GameManager::getInstance();
	if (c.hasLevelID && !gm->m_playLayer && !gm->m_levelEditorLayer)
	{
		int id = c.levelID;
		const char* tex = "GJ_button_01.png";
		if (id < 0)
		{
			id = -id;
			tex = "GJ_button_03.png";
		}
		else if (c.commentType == 3)
			tex = "GJ_button_05.png";
		auto idSpr = ButtonSprite::create(std::to_string(id), small ? 120 : 100, 0, 1.f, true,
										  GameToolbox::getTextureString("bigFont.fnt"), GameToolbox::getTextureString(tex), 30.f);
		idSpr->setScale(small ? 0.4f : 0.6f);
		const int levelID = c.levelID;
		const int type = c.commentType;
		auto idBtn = OnlineUI::item(idSpr, [levelID, type](Node*) {
			if (levelID == 0 || type == 3)
				return;
			auto search = GJSearchObject::create(kGJSearchTypeSearch, std::to_string(levelID < 0 ? -levelID : levelID));
			search->_searchMode = levelID < 0 ? 1 : 0;
			Director::getInstance()->pushScene(TransitionFade::create(0.5f, LevelBrowserLayer::scene(search)));
		});
		idBtn->setSizeMult(1.2f);
		menu->addChild(idBtn);
		idBtn->setPosition(toMenu({w - (small ? 111.f : 135.f), h - (small ? 11.5f : 19.5f)}));
	}

	// spam: a "Show" button instead of likes / delete / options / age: ButtonSprite("Show", 40, 0, 0.6, absolute,
	// goldFont, GJ_button_04, 30), compact x0.8, size mult 1.2, at (w - width/2 - 9, h/2); onUnhide clears the flag
	if (c.isSpam)
	{
		auto showSpr = ButtonSprite::create("Show", 40, 0, 0.6f, true, GameToolbox::getTextureString("goldFont.fnt"),
											GameToolbox::getTextureString("GJ_button_04.png"), 30.f);
		if (small) showSpr->setScale(0.8f);
		auto show = OnlineUI::item(showSpr, [this](Node*) { onUnhide(); });
		show->setSizeMult(1.2f);
		menu->addChild(show);
		show->setPosition(toMenu({w - showSpr->getContentSize().width * 0.5f - 9.f, h * 0.5f}));
		return;
	}

	// likes / dislikes: the icon, the bigFont count beside it, then the icon moves up 2 and becomes a size-mult-2 button
	const float likeIconScale = small ? 0.6f : 0.8f;
	_likeIcon = Sprite::createWithSpriteFrameName(c.likes < 0 ? "GJ_dislikesIcon_001.png" : "GJ_likesIcon_001.png");
	_likeIcon->setScale(likeIconScale);
	const Vec2 likePos{w - (small ? 32.f : 35.f) - (small ? 0.f : 4.f) - (small ? 16.f : 20.f), h - (small ? 14.f : 20.f)};
	_likeLabel = Label::createWithBMFont(GameToolbox::getTextureString("bigFont.fnt"), fmt::format("{}", c.likes));
	_layer->addChild(_likeLabel);
	_likeLabel->setAnchorPoint({0.5f, 0.5f});
	_likeLabel->setPosition(likePos + Vec2((small ? 8.f : 14.f) + (small ? 12.f : 13.f), small ? 1.f : 0.5f));
	GameToolbox::limitLabelWidth(_likeLabel, small ? 15.f : 28.f, small ? 0.3f : 0.4f, 0.f);
	// 0x1548c0: logged in only; the like type by comment kind (account post 3 with its accountID, list type 3 -> 6,
	// 4 -> 7, 5 -> 8, else 2 with the levelID); not your own or an already liked comment; then LikeItemLayer
	auto likeBtn = OnlineUI::item(_likeIcon, [this](Node*) {
		if (GameToolbox::accountID() <= 0)
		{
			GJSocialManager::showAccountRequiredAlert("like <cg>comments</c>");
			return;
		}
		int type = 2, special = _comment.levelID;
		if (_comment.commentType == 3) { type = 6; special = 0; }
		else if (_comment.commentType == 4) type = 7;
		else if (_comment.commentType == 5) type = 8;
		else if (_options.isAccountPost) { type = 3; special = _comment.accountID; }
		auto glm = GameLevelManager::getInstance();
		if (glm->hasLikedItem(type, _comment.commentID, special))
			return;
		if (_comment.userID == GameToolbox::accountUserID()
			|| (_comment.accountID && _comment.accountID == GameToolbox::accountID()))
			return;
		LikeItemLayer::create(type, _comment.commentID, special, [this](bool like) { likedItem(like); })->show();
	});
	likeBtn->setSizeMult(2.f);
	menu->addChild(likeBtn);
	likeBtn->setPosition(toMenu(likePos + Vec2(0.f, 2.f)));

	// delete (0x154071..0x1542d5): your own comment (+0x184), a post on your own profile (+0x258, +0x194),
	// or a comment on your own saved level (getSavedLevel, not RobTop's comment); types 4 / 5 only your own.
	// The moderator branches (GameManager +0x428 mod level, the mod checkbox) are not ported: OpenDash has no mod level.
	{
		const int myUserID = GameToolbox::accountUserID();
		bool ownLevel = false;
		if (c.commentType != 4 && c.levelID > 0 && c.commentType != 3 && c.accountID != 71)
		{
			GJGameLevel* saved = glm->getSavedLevel(c.levelID);
			ownLevel = saved && myUserID > 0 && saved->_playerID == myUserID;
		}
		// a list comment (levelID <= 0) or type 3: comment +0x1ca, set by InfoLayer when the viewer owns the list
		else if (c.commentType != 4 && (c.levelID <= 0 || c.commentType == 3) && c.accountID != 71 && _options.listOwner)
			ownLevel = true;
		const bool own = myUserID > 0 && myUserID == c.userID;
		bool showDelete;
		if (c.commentType == 4 || c.commentType == 5)
			showDelete = own;
		else
			showDelete = (account && c.accountID == GameToolbox::accountID()) || own || ownLevel;
		if (showDelete)
		{
			auto delSpr = Sprite::createWithSpriteFrameName("GJ_deleteIcon_001.png");
			delSpr->setScale((small ? 0.6f : 0.8f) * 0.95f);
			auto del = OnlineUI::item(delSpr, [this](Node*) { onConfirmDelete(); });
			del->setSizeMult(2.f);
			menu->addChild(del);
			del->setPosition(likeBtn->getPosition() + Vec2(small ? -20.f : -24.f, -1.f));
		}
	}

	// options: a "..." bigFont label (scale 0.5, compact 0.4; opacity 120), size mult 1.6, at (w-12, h-9), compact (w-10, h-7)
	auto dots = Label::createWithBMFont(GameToolbox::getTextureString("bigFont.fnt"), "...");
	dots->setScale(small ? 0.4f : 0.5f);
	dots->setOpacity(120);
	auto opt = OnlineUI::item(dots, [this](Node*) { onOptions(); });
	opt->setSizeMult(1.6f);
	menu->addChild(opt);
	opt->setPosition(toMenu({w - (small ? 10.f : 12.f), h - (small ? 7.f : 9.f)}));

	// age ("%s ago"): chatFont, black at opacity 140
	if (!c.age.empty())
	{
		_ageLabel = Label::createWithBMFont(GameToolbox::getTextureString("chatFont.fnt"), fmt::format("{} ago", c.age));
		_layer->addChild(_ageLabel, 1);
		_ageLabel->setAnchorPoint({1.f, 0.5f});
		_ageLabel->setScale(small ? 0.4f : 0.55f);
		_ageLabel->setColor({0, 0, 0});   // 0x702f60
		_ageLabel->setOpacity(140);
		_ageLabel->setPosition({w - (small ? 8.f : 11.f), small ? 7.f : 14.f});
	}
}

// The comment text: the bubble, the length scale, the spam notice, one chatFont line with emotes (compact) or a
// wrapped text, and the RobTop / creator / moderator colours.
void CommentCell::buildText(float w, float h)
{
	const bool small = _options.small;
	const GJComment& c = _comment;
	const int maxEmotes = EmoteConfig::limits().maxComment;
	if (!small)
	{
		auto bubble = ui::Scale9Sprite::create(GameToolbox::getTextureString("square02b_001.png"), Rect(0, 0, 80, 80));
		bubble->setContentSize({w - 10.f, h - 12.f});
		_layer->addChild(bubble, -1);
		bubble->setPosition({w * 0.5f, h * 0.5f});
		bubble->setColor({130, 64, 33});
		bubble->setOpacity(100);
	}

	std::string text = cleanText(c.text);
	const int cap = _options.isAccountPost ? 180 : 100;
	// the length counts each of the first maxcomment emotes as one character
	const int len = std::min(EmoteText::visibleLength(text, maxEmotes), cap);
	const float minScale = small ? 0.6f : 0.7f;
	const float scale = (float)len > (float)cap * 0.5f ? minScale + ((float)(cap - len) / (float)cap) * (1.f - minScale) : 1.f;
	if (c.isSpam) text = small ? "Comment flagged as spam" : "<cy>Comment flagged as spam</c>";

	// RobTop; the creator of the comment's level (a saved or daily level); a moderator's own colour
	bool colored = false;
	Color32 textColor{255, 255, 255, 255};
	GJGameLevel* level = nullptr;
	if (c.accountID != 71)
	{
		GameLevelManager* glm = GameLevelManager::getInstance();
		level = glm->getSavedLevel(c.levelID);
		if (!level)
			for (const auto& entry : glm->getDailyLevels())
				if (entry.second && entry.second->_levelID == c.levelID)
				{
					level = entry.second;
					break;
				}
	}
	if (c.accountID == 71) { textColor = {50, 255, 255, 255}; colored = true; }
	else if (level && level->_playerID == c.userID) { textColor = {255, 255, 75, 255}; colored = true; }
	else if (c.modBadge > 0 && !_options.isAccountPost) { textColor = {c.r, c.g, c.b, 255}; colored = true; }

	if (small)
	{
		// one CCLabelBMFont line limited to 270 (0.7), its emotes added beside it
		std::vector<const EmoteInfo*> emotes;
		auto line = Label::createWithBMFont(GameToolbox::getTextureString("chatFont.fnt"), EmoteText::labelString(text, maxEmotes, emotes));
		_layer->addChild(line);
		line->setAnchorPoint({0.f, 0.5f});
		line->setPosition({10.f, h * 0.5f - 9.f});
		GameToolbox::limitLabelWidth(line, 270.f, 0.7f, 0.f);
		if (colored) line->setColor(textColor);
		EmoteText::addLabelEmotes(line, _layer, emotes);
	}
	else
	{
		auto area = TextArea::create(text, "chatFont.fnt", 1.f, ((w - 10.f) - 45.f) * 1.1f / scale, {0.f, 1.f}, 20.f, !c.isSpam,
									 maxEmotes);
		_layer->addChild(area);
		area->setAnchorPoint({0.f, 0.5f});
		area->setPosition({10.f, h * 0.5f});
		area->setScale(scale);
		if (colored) area->colorAllCharactersTo(textColor);
	}
}

// CommentCell::onUnhide (2.2081 0xb8310): the spam flag is cleared and the cell reloads the comment
void CommentCell::onUnhide(ax::Object*)
{
	_comment.isSpam = false;
	loadFromComment(&_comment);
}

void CommentCell::updateLabelValues()
{
	setLikeCount(_comment.likes);
}

void CommentCell::setLikeCount(int likes)
{
	if (_likeLabel)
	{
		_likeLabel->setString(fmt::format("{}", likes));
		GameToolbox::limitLabelWidth(_likeLabel, _options.small ? 15.f : 28.f, _options.small ? 0.3f : 0.4f, 0.f);
	}
	if (_likeIcon)
		_likeIcon->setSpriteFrame(SpriteFrameCache::getInstance()->getSpriteFrameByName(likes < 0 ? "GJ_dislikesIcon_001.png" : "GJ_likesIcon_001.png"));
}

// CommentCell::likedItem (0x153560): the stored like count moves by one and the labels follow
void CommentCell::likedItem(bool like)
{
	_comment.likes += like ? 1 : -1;
	updateLabelValues();
}

void CommentCell::onViewProfile()
{
	if (_comment.accountID > 0)
		ProfilePage::create(_comment.accountID, false)->show();
}

// CommentCell::onConfirmDelete (0x153660): "Delete Comment" (300 px); the confirm button runs
// deleteComment(commentID, cType, id), cType 1 + the profile id on a profile wall
void CommentCell::onConfirmDelete()
{
	auto alert = AlertLayer::create("Delete Comment", "Are you sure you want to <cr>delete</c> this comment?", "Cancel", "Delete", 300.f,
		nullptr, [this](Node*) {
			if (_options.isAccountPost)
				GameLevelManager::getInstance()->deleteAccountComment(_options.ownerAccountID, _comment.commentID);
			else
				GameLevelManager::getInstance()->deleteLevelComment(_options.level ? _options.level->_levelID : _comment.levelID, _comment.commentID);
			_deleted = true;
			_comment.commentDeleted = true;   // GD m_commentDeleted
			setVisible(false);
		});
	alert->show();
}

// the "..." button (0x154d10): Report is offered unless the comment is your own post / comment or of type 4 / 5
void CommentCell::onOptions()
{
	const GJComment& c = _comment;
	const int myUserID = GameToolbox::accountUserID();
	const bool ownPost = _options.isAccountPost && c.accountID == GameToolbox::accountID();
	const bool own = myUserID > 0 && myUserID == c.userID;
	const bool showReport = !ownPost && !own && c.commentType != 4 && c.commentType != 5;
	CommentOptionsPopup::create(_comment, showReport)->show();
}

// smoke entries: cmc_level:<levelID>, cmc_posts:<accountID>, cmc_history:<userID>, cmc_upload:<levelID>,
// cmc_delete:<levelID>:<commentID> (mutating POSTs blocked by OPENDASH_NET_READONLY)

#include "SmokeRegistry.h"
#include "InfoLayer.h"
#include "axmol/base/Director.h"
#include "axmol/ui/ListView.h"

namespace
{
	// a smoke-only list of comment rows, shown on the running scene (no PopupLayer)
	struct CmcRowsDelegate : GameLevelManager::CommentDelegate
	{
		std::string key;
		bool accountPosts = false;
		int ownerID = 0;
		void loadCommentsFinished(const GameLevelManager::CommentResult& result, const std::string& k) override
		{
			if (k != key)
				return;
			const Size win = Director::getInstance()->getCanvasSize();
			auto bg = LayerColor::create(Color32(0, 0, 0, 160), win.width, win.height);
			auto view = ui::ListView::create();
			view->setDirection(ui::ScrollView::Direction::VERTICAL);
			view->setClippingEnabled(true);
			view->setClippingType(ui::Layout::ClippingType::SCISSOR);
			view->setContentSize({352.f, 300.f});
			int row = 0;
			for (const auto& c : result.comments)
			{
				CommentCell::Options o;
				o.isAccountPost = accountPosts;
				o.ownerAccountID = ownerID;
				o.row = row++;
				view->pushBackCustomItem(CommentCell::create(c, o, 352.f));
			}
			view->setPosition({(win.width - 352.f) * 0.5f, (win.height - 300.f) * 0.5f});
			bg->addChild(view);
			Director::getInstance()->getRunningScene()->addChild(bg, 1000);
		}
		void loadCommentsFailed(const std::string& k) override
		{
			(void)k;
		}
	};
	CmcRowsDelegate gCmcRows;
}

OD_SMOKE_UI(cmc_level)
{
	const int levelID = std::atoi(arg.c_str());
	GJGameLevel* level = GJGameLevel::createWithMinimumData("comments", "", levelID);
	InfoLayer::create(level)->show();
}

OD_SMOKE_UI(cmc_posts)
{
	const int accountID = std::atoi(arg.c_str());
	gCmcRows.accountPosts = true;
	gCmcRows.ownerID = accountID;
	gCmcRows.key = GameLevelManager::getAccountCommentKey(accountID, 0);
	GameLevelManager::getInstance()->_commentDelegate = &gCmcRows;
	GameLevelManager::getInstance()->getAccountComments(accountID, 0, 0);
}

OD_SMOKE_UI(cmc_history)
{
	const int userID = arg.empty() ? 71 : std::atoi(arg.c_str());
	gCmcRows.accountPosts = false;
	gCmcRows.ownerID = 0;
	gCmcRows.key = GameLevelManager::getCommentKey(userID, 0, 0, 1);
	GameLevelManager::getInstance()->_commentDelegate = &gCmcRows;
	GameLevelManager::getInstance()->getLevelComments(userID, 0, 0, 0, 1, false);
}

OD_SMOKE_UI(cmc_upload)
{
	const int levelID = std::atoi(arg.c_str());
	GameLevelManager::getInstance()->uploadLevelComment(levelID, "OpenDash smoke comment", 0);
}

OD_SMOKE_UI(cmc_delete)
{
	const auto colon = arg.find(':');
	const int levelID = std::atoi(arg.c_str());
	const int commentID = colon == std::string::npos ? 0 : std::atoi(arg.c_str() + colon + 1);
	GameLevelManager::getInstance()->deleteLevelComment(levelID, commentID);
}
