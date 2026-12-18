#pragma once

#include <memory>
#include <string>

#include "PopupLayer.h"
#include "GameLevelManager.h"
#include "axmol/base/RefPtr.h"

class GJGameLevel;
class GJUserScore;
class GJEditorSoundConfig;
class LoadingCircle;
class MenuItemSpriteExtra;

namespace ax
{
	class Label;
	class LayerColor;
}

// GD InfoLayer (init 0x3cdd50): the comments browser (getGJComments21.php) with recent/liked sorting, extended and compact
// modes. Mode 0: a level's "i" popup (description, version / id); 1: a user's comment history (getGJCommentHistory.php);
// 2: a list's comments.
class InfoLayer : public PopupLayer, public GameLevelManager::CommentDelegate, public GameLevelManager::CommentUploadDelegate
{
public:
	static InfoLayer* create(GJGameLevel* level);
	// InfoLayer::create (0x3cdb00): score -> mode 1, else list -> mode 2, else the level
	static InfoLayer* create(GJGameLevel* level, const GJUserScore* score, const std::shared_ptr<GJLevelList>& list);
	~InfoLayer() override;
	void close() override;

	void loadCommentsFinished(const GameLevelManager::CommentResult& result, const std::string& key) override;
	void loadCommentsFailed(const std::string& key) override;

	// InfoLayer::onLevelInfo (:375284): the "Level Info" alert (uploaded / updated / stars requested / original)
	static void showLevelInfo(GJGameLevel* level);
	bool init(GJGameLevel* level);
	bool init(GJGameLevel* level, const GJUserScore* score, const std::shared_ptr<GJLevelList>& list);
	// InfoLayer::init (0x3cdd50) with GD's parameters: every create goes through it. A score -> its comment history, a
	// list -> the list's comments, else the level; the sound config variant is not ported (soundConfig is ignored)
	OD_HOOKABLE bool init(GJGameLevel* level, GJUserScore* score, GJLevelList* list, GJEditorSoundConfig* soundConfig);
	// loadPage (0x3d1560), public as in GD
	OD_HOOKABLE void loadPage(int page, bool force);

private:
	void setupCommentsBrowser(const std::vector<ax::RefPtr<GJComment>>* comments);
	void setupPageInfo(const GameLevelManager::PageInfo& info);
	void updateCommentModeButtons();
	void reloadWindow();
	bool isExtended() const;
	bool commentsDisabled() const;   // 0x3cfe30 (parental gv 0218 / 0219 / 0075; 0076 on a comment history)
	bool isSmall() const;
	int commentTargetID() const;   // 0x3cff60: the comment key's id (level ID, the user's userID, or -listID)
	void onRefreshComments();      // 0x3d0330
	void onLevelInfo();            // 0x3d0d00

	GJGameLevel* _level = nullptr;
	ax::RefPtr<GJUserScore> _score;          // m_score (mode 1)
	std::shared_ptr<GJLevelList> _levelList;      // m_levelList (mode 2)
	int _mode = 0;                                // m_mode: the comment key's type
	void onComment();   // 0x3d0780
	// CommentUploadDelegate (commentUploadFinished 0x3d2340 / commentUploadFailed 0x3d2400)
	void commentUploadFinished(int id) override;
	void commentUploadFailed(int id, GameLevelManager::CommentError error) override;
	void commentDeleteFailed(int id, int page) override {}
	ax::LayerColor* _list = nullptr;
	LoadingCircle* _loading = nullptr;
	MenuItemSpriteExtra* _prevBtn = nullptr;
	MenuItemSpriteExtra* _nextBtn = nullptr;
	MenuItemSpriteExtra* _loadBtn = nullptr;
	MenuItemSpriteExtra* _refreshBtn = nullptr;   // m_refreshCommentsBtn +0x358
	MenuItemSpriteExtra* _likesBtn = nullptr;
	MenuItemSpriteExtra* _timeBtn = nullptr;
	ax::Label* _pageLabel = nullptr;
	ax::Label* _noComments = nullptr;
	std::string _key;
	int _page = 0;
	int _total = 0, _offset = 0, _count = 0;

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/InfoLayer.inc>
#endif
};
