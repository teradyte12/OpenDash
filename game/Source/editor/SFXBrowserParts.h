#pragma once
// SFXBrowser's parts: SFXSearchResult, CustomSFXCell, SelectSFXSortLayer
#include <memory>
#include <string>
#include <vector>

#include "CustomSFXWidget.h"
#include "PopupLayer.h"
#include "axmol/ui/Widget.h"

struct SFXInfo;
class SFXBrowser;
class SelectSFXSortLayer;

// SFXSearchResult (MusicSearchResult with audio type 1): the entries one browser view shows
class SFXSearchResult
{
public:
	// SFXSearchResult::create 0x49ad50
	explicit SFXSearchResult(int sfxID) : _sfxID(sfxID) {}

	// updateObjects 0x49ae70: fills objects for the view, folder, query and sort
	void updateObjects(int sortType);
	// 0x49b930: the page holding the id (view 0: the sfx id)
	int getSelectedPage(int id, int amount) const;
	// SFXBrowser::refreshLevelIDList 0x61b8a0's list: the library sounds the editor level's SFX triggers use
	void refreshLevelIDList();
	const SFXInfo* folder() const;
	void setFolder(const SFXInfo* folder);

	std::vector<const SFXInfo*> objects;   // +0x40 m_filterObjects
	int page = 0;                          // +0x60
	std::string query;                     // +0x68
	int sortType = 0;                      // +0x88
	// +0x94: 0 library, 1 favourites, 2 recent, 3 this level, 4 custom SFX
	int view = 0;
	std::vector<int> levelSFX;             // +0x58: the level's library ids
	std::vector<const SFXInfo*> levelObjects;   // +0x58 m_startIndex: refreshLevelIDList's objects
	bool hasLevelObjects = false;

private:
	static int folderKey(const SFXInfo* folder);
	int _sfxID = 0;                        // create's id
	int _folderID = 0;                     // +0xb8 m_folderObject (by id: the library can be parsed again)
	bool _folderCustom = false;            // the folder is in the custom tree (_folderID = its custom id)
};

// CustomSFXCell (TableViewCell, CustomSFXDelegate): one list row holding a CustomSFXWidget
class CustomSFXCell : public ax::ui::Widget, public CustomSFXDelegate
{
public:
	static CustomSFXCell* create(SFXBrowser* browser, const SFXInfo& object, int index, bool compact, float width, float height);
	~CustomSFXCell() override;

	void loadFromObject(const SFXInfo& object);   // 0x150920
	void updateBGColor(int index);                // 0x150c00

	void sfxObjectSelected(SFXInfoObject*) override;   // 0x150a80: cellPerformedAction(1)
	int getActiveSFXID() override;                     // 0x150580
	int getActiveCustomSFXID() override;               // 0x150be0
	void sfxAddToFolder(SFXInfoObject*) override;      // 0x150ac0: cellPerformedAction(7)
	void sfxEditCustomObject(SFXInfoObject*) override; // 0x150b00: cellPerformedAction(6)
	void sfxToggleCustomSelect(SFXInfoObject*) override;   // 0x150b40: cellPerformedAction(8)
	bool isCustomEntrySelected(int id) override;       // 0x150b80
	bool inCustomSFXTree() override;                   // 0x150ba0
	bool showsSFXInfoButton() override;                // 0x150bc0

	int sfxID() const { return _sfxID; }
	bool isFolder() const { return _folder; }
	const SFXInfo* object() const { return _object.get(); }   // +0x238 m_sfxObject (a copy)

private:
	SFXBrowser* _browser = nullptr;   // the TableViewCellDelegate
	ax::LayerColor* _bg = nullptr;    // TableViewCell m_backgroundLayer
	ax::Node* _mainLayer = nullptr;   // TableViewCell m_mainLayer
	float _width = 0.f, _height = 0.f;
	std::unique_ptr<SFXInfo> _object;   // +0x238 m_sfxObject
	int _sfxID = 0;
	bool _folder = false;
	bool _selected = false;           // +0x240
	bool _customSelected = false;     // +0x241
	bool _compact = false;            // +0x242
};

class SelectSFXSortDelegate
{
public:
	virtual ~SelectSFXSortDelegate() = default;
	virtual void sortSelectClosed(SelectSFXSortLayer*) {}
};

// SelectSFXSortLayer (create 0x620a60, init 0x620b60): six sort buttons
class SelectSFXSortLayer : public PopupLayer
{
public:
	static SelectSFXSortLayer* create(int sortType);
	bool init(int sortType);
	void onSelect(ax::Node* sender);   // 0x621200
	void onClose();                    // 0x99f60

	int _sortType = 0;                           // +0x298
	SelectSFXSortDelegate* _delegate = nullptr;  // +0x2a0
};
