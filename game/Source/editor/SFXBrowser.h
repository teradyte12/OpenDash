#pragma once
// GD 2.2091 SFXBrowser (create 0x6166e0, init 0x616760): the SFX library browser
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "PopupLayer.h"
#include "editor/SFXBrowserParts.h"

class SFXBrowser;
class GDTextInput;
class MenuItemSpriteExtra;
namespace ax
{
	class Label;
	class Sprite;
	namespace ui
	{
		class ListView;
	}
}

class SFXBrowserDelegate
{
public:
	virtual ~SFXBrowserDelegate() = default;
	virtual void sfxBrowserClosed(SFXBrowser*) {}
};

class SFXBrowser : public PopupLayer, public SelectSFXSortDelegate
{
public:
	~SFXBrowser() override;

	// create(sfxID, customSFXID) 0x6166e0: the browser opens on the folder (and page) holding sfxID with it selected.
	// SetupSFXPopup::onBrowseSFX 0x5dea10 passes its sound ID and key 601; the caller sets _delegate (+0x458) and shows it.
	static SFXBrowser* create(int sfxID, int customSFXID);
	SFXBrowserDelegate* _delegate = nullptr;   // +0x458 (onClose 0x620830 calls sfxBrowserClosed)
	// +0x400 m_selectedCustomID: the selected custom SFX id (init's 2nd argument; a picked library sound sets it to its
	// custom id, 0). SetupSFXPopup::sfxBrowserClosed 0x5dea90 writes it to key 601.
	int _field400 = 0;
	// +0x440 m_sfxID: the selected library SFX id (init's 1st argument, then the last sound picked in the list).
	// SetupSFXPopup::sfxBrowserClosed 0x5dea90 writes it to key 392 (the trigger's sound ID).
	int _field440 = 0;

	// keyBackClicked 0x620a50
	void onKeyBack() override { onClose(); }

	// TableViewCellDelegate (the list's cells call these)
	bool cellPerformedAction(CustomSFXCell* cell, int action);   // 0x61f960
	int getSelectedCellIdx() const { return _field440; }          // 0x6202c0
	int getSelectedCellCustomIdx() const { return _field400; }    // 0x620270
	bool allowsCustomSFXActions() const { return true; }   // 0x3ff70
	bool isCustomIDSelected(int id) const { return _selectedCustomIDs.contains(id); }   // 0x61cf00
	bool inCustomSFXTree() const;      // 0x620280
	bool showsSFXInfoButton() const;   // 0x6202a0
	bool shouldSnapToSelected() const { return _snapToSelected; }   // 0x6202d0

	void sortSelectClosed(SelectSFXSortLayer* layer) override;   // 0x61f260
	// SFXSettingsPopup::onClose 0x61f6f0: a changed setting rebuilds a search on the next frame
	void settingsChanged();

private:
	bool init(int sfxID, int customSFXID);   // 0x616760
	void trySetupSFXBrowser();               // 0x6189a0
	void setupSFXBrowser();                  // 0x618a20
	void setupList(std::shared_ptr<SFXSearchResult> result);   // 0x619900
	void updateSelectionUI();                // 0x61a4b0
	void fitFolderPath();                    // 0x61a9f0
	void updatePageLabel();                  // 0x6203b0
	void rebuildContent();                   // 0x61f6b0 -> 0x61bcc0
	void restoreListScroll(float y);         // 0x61b7d0
	void switchToView(int view);             // 0x61b3d0
	float listScrollY() const;

	void onClose();                          // 0x620830
	void onUpdateLibrary(bool fromButton);   // 0x618920
	void onToggleView(ax::Node* sender);     // 0x61b360
	void onPage(ax::Node* sender);           // 0x6202e0
	void onExitFolder();                     // 0x620590
	void onSorting();                        // 0x61f210
	void onToggleCompactMode();              // 0x61f2a0
	void onToggleSearch();                   // 0x61f340
	void onClearSearchText();                // 0x61f760
	void textChanged();                      // 0x61f7a0
	void setSearchActive(bool active);
	void musicActionFinished(int action);    // 0x619720
	void musicActionFailed(int action);      // 0x6197c0
	void onNewFolder();                      // 0x61bd50
	void onSelectAll();                      // 0x61bee0
	void onDeleteSelected();                 // 0x61c940
	void deleteSelected();                   // 0x61cbc0
	void onSettings();                       // 0x61f560
	// SetTextPopupDelegate::setTextPopupClosed 0x61e530: a new folder, or the rename of _renameID
	void setTextPopupClosed(const std::string& text);
	void scheduleRebuild();                  // scheduleOnce(0x5bd00): rebuildContent on the next frame
	void reloadRows();

	std::shared_ptr<SFXSearchResult> _searchResult;   // +0x2c8
	std::vector<const SFXInfo*> _pageObjects;         // +0x2d0 m_sfxObjects
	ax::Node* _listLayer = nullptr;                   // +0x2d8
	ax::ui::ListView* _list = nullptr;
	ax::Label* _nameLabel = nullptr;                  // +0x2e0
	ax::Label* _pathLabel = nullptr;                  // +0x2e8
	std::string _folderPath;                          // +0x2f8
	ax::Label* _infoLabel = nullptr;                  // +0x318
	ax::Label* _pageLabel = nullptr;                  // +0x320
	MenuItemSpriteExtra* _prevButton = nullptr;       // +0x328
	MenuItemSpriteExtra* _nextButton = nullptr;       // +0x330
	MenuItemSpriteExtra* _backButton = nullptr;       // +0x338
	MenuItemSpriteExtra* _refreshButton = nullptr;    // +0x340
	MenuItemSpriteExtra* _findButton = nullptr;       // +0x348
	GDTextInput* _searchInput = nullptr;              // +0x350
	ax::Node* _searchBG = nullptr;                    // +0x358
	MenuItemSpriteExtra* _clearSearchButton = nullptr;   // +0x360
	std::vector<ax::Node*> _searchControls;           // +0x368
	bool _searchActive = false;                       // +0x370
	MenuItemSpriteExtra* _favoritesButton = nullptr;  // +0x378
	MenuItemSpriteExtra* _recentButton = nullptr;     // +0x380
	MenuItemSpriteExtra* _levelButton = nullptr;      // +0x388
	MenuItemSpriteExtra* _settingsButton = nullptr;   // +0x2f0
	MenuItemSpriteExtra* _customButton = nullptr;     // +0x390
	MenuItemSpriteExtra* _newFolderButton = nullptr;  // +0x398
	MenuItemSpriteExtra* _selectAllButton = nullptr;  // +0x3d0
	MenuItemSpriteExtra* _moveButton = nullptr;       // +0x3d8
	MenuItemSpriteExtra* _deleteButton = nullptr;     // +0x3e0
	ax::Label* _selectedLabel = nullptr;              // +0x3e8
	std::set<int> _selectedCustomIDs;                 // +0x3f0
	int _addSFXID = 0;                                // +0x404: the sound action 7 files
	int _addCustomID = 0;                             // +0x408
	int _renameID = 0;                                // +0x40c: the custom id being renamed (0: a new folder)
	int _savedLibraryFolderID = 0;                    // +0x410
	int _savedCustomFolderID = 0;                     // +0x414
	int _savedLibraryPage = 0;                        // +0x418
	float _savedLibraryScroll = 0.f;                  // +0x41c
	// +0x420: (view, folder id) -> (page, list scroll) of the folders entered
	std::map<std::pair<int, int>, std::pair<int, float>> _folderPositions;
	int _savedCustomPage = 0;                         // +0x430
	float _savedCustomScroll = 0.f;                   // +0x434
	ax::Sprite* _circleSprite = nullptr;              // +0x438 (LoadingCircleSprite)
	int _libraryVersion = 0;                          // +0x444
	int _cellAmount = 20;                             // +0x448
	bool _gettingURL = false;                         // +0x44c
	bool _selectedCell = false;                       // +0x44d
	bool _snapToSelected = false;                     // +0x44e
	bool _compactMode = false;                        // +0x44f
	int _sortType = 0;                                // +0x450
	int _lastFolderView = 0;                          // +0x454
	bool _autoUpdating = false;                       // +0x460
};
