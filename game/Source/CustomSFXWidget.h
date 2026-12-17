#pragma once
// GD 2.2091 CustomSFXWidget (init 0x1601f0) and CustomSFXDelegate: one SFX library entry with its play / select / download
// buttons, shown by SetupSFXPopup and by SFXBrowser's cells (CustomSFXCell).
#include <memory>

#include "axmol/scene/Node.h"

struct SFXInfo;
class MenuItemSpriteExtra;
class GDMenu;
namespace ax
{
	class Label;
	class Sprite;
}

// GD's SFXInfoObject (0x4977a0): the library entry the widget shows
using SFXInfoObject = SFXInfo;

class CustomSFXDelegate
{
public:
	virtual ~CustomSFXDelegate() = default;
	virtual void sfxObjectSelected(SFXInfoObject*) {}
	virtual int getActiveSFXID() { return 0; }
	virtual int getActiveCustomSFXID() { return 0; }
	virtual bool overridePlaySFX(SFXInfoObject*) { return false; }
	virtual void sfxAddToFolder(SFXInfoObject*) {}
	virtual void sfxEditCustomObject(SFXInfoObject*) {}
	virtual void sfxToggleCustomSelect(SFXInfoObject*) {}
	virtual bool isCustomEntrySelected(int) { return false; }
	virtual bool inCustomSFXTree() { return false; }
	virtual bool showsSFXInfoButton() { return false; }
};

class CustomSFXWidget : public ax::Node
{
public:
	~CustomSFXWidget() override;

	// CustomSFXWidget::create 0x160070 (GD's seven flags, in order): a = showDelete, e = compact, f = favourite heart,
	// g = custom SFX actions; b, c, d are ignored (init gets showPlay = 1, showDownload = 1, noBackground = 0)
	static CustomSFXWidget* create(SFXInfoObject* sfx, CustomSFXDelegate* delegate, bool a, bool b, bool c, bool d, bool e, bool f, bool g);
	// The widget keeps its own copy of the entry: the delegate calls get a pointer to that copy.
	void updateSFXObject(SFXInfoObject* sfx);   // inline in GD
	void updateLengthMod(float mod);            // inline in GD: +0x1f4 m_lengthMod
	void updateSFXInfo();                       // 0x1625f0

	SFXInfoObject* sfxObject() const { return _object.get(); }

private:
	bool init(SFXInfoObject* sfx, CustomSFXDelegate* delegate, bool showDelete, bool showPlay, bool showDownload, bool noBackground,
			  bool compact, bool favourite, bool customActions);
	void onDownload();                  // 0x161e50
	void onCancelDownload();            // 0x161d90
	void onSelect();                    // 0x162060
	void onToggleFavorite();            // 0x162080
	void onDelete();                    // 0x161810
	void onPlayback();                  // 0x162220
	void onShowInfo();                  // 0x163130
	void startMonitorDownload();        // 0x161fb0
	void updateDownloadProgress(float); // 0x162480
	void updateProgressBar(int percent);   // 0x162550
	void showLoadingArt();              // 0x161b30
	void hideLoadingArt();              // 0x161cf0
	float infoButtonWidth() const;      // 0x1630c0
	void downloadSFXFinished(int sfxID);             // 0x1637f0
	void downloadSFXFailed(int sfxID, int error);    // 0x163870

	std::unique_ptr<SFXInfo> _object;             // +0x150 m_sfxObject
	GDMenu* _menu = nullptr;                      // +0x158 (CustomSFXRowMenu)
	ax::Label* _title = nullptr;                  // +0x160
	ax::Label* _idLabel = nullptr;                // +0x168
	ax::Label* _error = nullptr;                  // +0x170
	MenuItemSpriteExtra* _download = nullptr;     // +0x178
	MenuItemSpriteExtra* _cancel = nullptr;       // +0x180
	MenuItemSpriteExtra* _select = nullptr;       // +0x188
	MenuItemSpriteExtra* _play = nullptr;         // +0x190
	MenuItemSpriteExtra* _delete = nullptr;       // +0x198
	MenuItemSpriteExtra* _favorite = nullptr;     // +0x1a0
	MenuItemSpriteExtra* _plus = nullptr;         // +0x1a8
	MenuItemSpriteExtra* _options = nullptr;      // +0x1b0
	MenuItemSpriteExtra* _check = nullptr;        // +0x1b8
	MenuItemSpriteExtra* _info = nullptr;         // +0x1c0
	ax::Sprite* _groove = nullptr;                // +0x1c8
	ax::Sprite* _bar = nullptr;                   // +0x1d0
	ax::Sprite* _timeIcon = nullptr;              // +0x1d8
	CustomSFXDelegate* _delegate = nullptr;       // +0x1e0
	bool _showDelete = false;                     // +0x1e8
	bool _showPlay = true;                        // +0x1e9
	bool _showDownload = true;                    // +0x1ea
	bool _downloadStarted = false;                // +0x1eb
	bool _compact = false;                        // +0x1ec
	bool _favoriteAllowed = false;                // +0x1ed
	bool _customActions = false;                  // +0x1ee
	int _sfxID = 0;                               // +0x1f0
	float _lengthMod = 0.f;                       // +0x1f4
};
