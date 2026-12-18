#pragma once

#include <functional>
#include <map>
#include <string>
#include <vector>

#include "axmol/scene/Node.h"
#include "CustomSongDelegate.h"
#include "MusicDownloadManager.h"

class MenuItemSpriteExtra;

namespace ax
{
	class Label;
	class Menu;
	class Sprite;
}

// GD CustomSongWidget (init :294778) as LevelInfoLayer uses it: song title / artist / id + size, custom song download states, one download
// button for a 2.2 multi-asset level's missing songs and SFX.
class CustomSongWidget : public ax::Node
{
public:
	// songID > 0: a custom (Newgrounds / library) song; otherwise the official track `officialID`. LevelInfoLayer's layout,
	// created through init with the song object LevelInfoLayer::init (0x41e157) passes: SongInfoObject::create(songID), or
	// LevelTools::getSongObject(officialID) for an official track. The flags default to LevelInfoLayer's (and the editor's
	// level audio popup's, 0xbde40): (0,0,1,robtop,0,0,0,0,1)
	static CustomSongWidget* create(int songID, int officialID, CustomSongDelegate* delegate = nullptr, bool showSongSelect = false,
									bool showPlayMusic = false, bool showDownload = true, bool hideBackground = false, bool unk209b = true);
	// 0x169060 with GD's flags (the song is SongInfoObject::create(songID): the stored / library object, else "Unknown").
	// CustomSongLayer (1,1,1,0,0,0,0,0,0), CustomSongCell (1,1,0,0,0,0,0,0,0), SongSelectNode (0,1,0,0,1,0,0,0,0),
	// CustomMusicCell (1,1,1,0,0,1,cellIdx==1,1,0). isMusicLibrary = the 320x50 library row; noSelect hides the select button.
	static CustomSongWidget* create(int songID, CustomSongDelegate* delegate, bool showSongSelect, bool showPlayMusic, bool showDownload,
									bool isRobtopSong, bool hideBackground, bool isMusicLibrary, int noSelect, bool showFavourite, bool unk209b);
	// 0x169060: GD's create, with the song object itself
	static CustomSongWidget* create(SongInfo* songInfo, CustomSongDelegate* delegate, bool showSongSelect, bool showPlayMusic, bool showDownload,
									bool isRobtopSong, bool hideBackground, bool isMusicLibrary, int noSelect, bool showFavourite, bool unk209b);
	// CustomSongWidget::init (2.2091 0x1692e0): GD's signature; keeps a copy of the song object (m_songInfoObject), then builds
	// LevelInfoLayer's layout (a widget from create(songID, officialID)) or the 2.2091 one (initGD)
	OD_HOOKABLE bool init(SongInfo* songInfo, CustomSongDelegate* delegate, bool showSongSelect, bool showPlayMusic, bool showDownload,
						  bool isRobtopSong, bool hideBackground, bool isMusicLibrary, int noSelect, bool showFavourite, bool unk209b);
	~CustomSongWidget() override;
	// updateSongObject (inlined): show another song
	void updateSongObject(int songID);
	// updateSongObject (inlined in SongSelectNode::onSongMode 0x168880): show `songInfo` (null: none)
	void updateSongObject(SongInfo* songInfo);
	// m_songInfoObject: the widget's song object, null when it has none
	SongInfo* songObject() { return _hasSongObject ? &_songObject : nullptr; }
	// getSongInfoIfUnloaded 0x16b590
	void getSongInfoIfUnloaded();
	int songID() const { return _songID; }
	// updatePlaybackBtn 0x16c160
	void updatePlaybackBtn();
	CustomSongDelegate* _songDelegate = nullptr;   // +0x150
	// m_playbackDelegate: when set, the play button calls it instead of playing the song itself
	std::function<void(int songID)> _playbackDelegate;
	// m_isInCell: onSelect also tells every MusicDownloadManager delegate (songStateChanged)
	bool _isInCell = false;
	// +0x1fc m_lengthMod (0 = none): updateSongInfo shows the BPM at this speed too
	float _lengthMod = 0.f;

	void onDownload();
	void onMore();
	// MusicDownloadManager::showTOS 0x484c30: "I Accept" sets gv 0016, then accepted runs
	static void showTOS(std::function<void()> accepted);
	bool isSongDownloaded() const;

	// CustomSongWidget::updateWithMultiAssets(songIDs, sfxIDs, songSize) 0x16d380
	OD_HOOKABLE void updateWithMultiAssets(std::string songs, std::string sfx, int totalBytes);
	// CustomSongWidget::updateMultiAssetInfo 0x16d690
	OD_HOOKABLE void updateMultiAssetInfo(bool updateSong);
	// updateSongInfo 0x16c380: the labels and buttons from the song object
	OD_HOOKABLE void updateSongInfo();
	// onDelete 0x16b140: the delete button ("Delete Song" alert)
	OD_HOOKABLE void onDelete(ax::Object* sender);

	// m_songs / m_sfx: every asset of a multi-asset level and whether it is downloaded
	std::map<int, bool> m_songs;
	std::map<int, bool> m_sfx;

	OD_HOOKABLE void onSelect(ax::Object* sender = nullptr);     // 0x16bc40
	OD_HOOKABLE void onPlayback(ax::Object* sender = nullptr);   // 0x16bcd0

private:
	bool init(int songID, int officialID);
	// the 2.2091 widget (create with GD's flags)
	bool initGD(int songID, CustomSongDelegate* delegate, bool showSongSelect, bool showPlayMusic, bool showDownload, bool isRobtopSong,
				bool hideBackground, bool isMusicLibrary, int noSelect, bool showFavourite, bool unk209b);
	void addListenerGD();
	void positionInfoObjectsGD();
	void updateSongInfoGD2091();
	void updateDownloadProgressGD(float dt);
	void startDownloadGD();
	void onDownloadGD();
	void onFavourite();
	void onDeleteGD2091();
	void deleteSongGD();
	void onGetSongInfoGD();
	void updateErrorGD(int error);
	void showErrorGD(bool fast);
	void setLabelWidth(ax::Label* label, float width, float scale);
	bool _gd = false;
	bool _showSelect = false;      // +0x1f0
	bool _showPlay = false;
	bool _showDownload = false;
	bool _library = false;         // +0x1f5
	bool _favourite = false;       // +0x1f6
	bool _infoRequested = false;   // +0x1f3 m_isNotDownloading: the info is fetched, the download follows
	bool _waitingLibraryURL = false;   // m_hasLibrarySongs: download once the custom content URL arrives
	ax::Size _size;
	MenuItemSpriteExtra* _selectBtn = nullptr;
	MenuItemSpriteExtra* _playBtn = nullptr;
	MenuItemSpriteExtra* _heartBtn = nullptr;
	ax::Sprite* _ncsLogo = nullptr;
	ax::Node* _bgSpr = nullptr;    // library mode: the dark box behind the error text
	void updateSongInfoGD();
	void positionInfoObjects();
	void startDownload();
	void startMonitorDownload();
	void updateDownloadProgress(float dt);
	void updateProgressBar(float percent);
	void downloadFailed();
	void updateError(int error);
	void showError(bool fast);
	void onCancelDownload();
	void onGetSongInfo();
	// multi-asset downloads
	void startMultiAssetDownload();
	void processNextMultiAsset();
	void downloadAssetFinished(int id, int type);
	void downloadAssetFailed(int id, int type);

	// SongInfoObject::create(int) 0x4941e0: a copy of the stored / library object, else an "Unknown" one marked unloaded
	static SongInfo songObjectFor(int songID);
	// LevelTools::getSongObject 0x467d40: an official track's title and artist
	static SongInfo officialSongObject(int id);
	// the stored object `info` becomes the widget's (loadSongInfoFinished 0x16dee0 replaces m_songInfoObject): returns the
	// widget's copy, or null for no info
	const SongInfo* adoptSongObject(const SongInfo* info);

	// m_songInfoObject (GD retains a CCObject; OpenDash keeps a copy for the widget's life)
	SongInfo _songObject;
	bool _hasSongObject = false;
	// made by create(songID, officialID): LevelInfoLayer's layout (init(songID, officialID))
	bool _levelPage = false;
	int _songID = 0;
	int _officialID = 0;
	bool _isRobtopSong = false;
	bool _waitingForInfo = false;   // +351: download right after the song info arrives
	bool _unknown = false;          // SongInfoObject +304: no info loaded yet

	ax::Menu* _menu = nullptr;
	ax::Label* _title = nullptr;
	ax::Label* _artist = nullptr;
	ax::Label* _songIDLabel = nullptr;
	ax::Label* _error = nullptr;
	MenuItemSpriteExtra* _downloadBtn = nullptr;
	MenuItemSpriteExtra* _cancelBtn = nullptr;
	MenuItemSpriteExtra* _deleteBtn = nullptr;
	MenuItemSpriteExtra* _getInfoBtn = nullptr;
	MenuItemSpriteExtra* _moreBtn = nullptr;   // +0x1a8 (onMore: SongInfoLayer)
	MenuItemSpriteExtra* _infoBtn = nullptr;   // m_infoBtn (2.2091 widget only)
	MenuItemSpriteExtra* _usageBtn = nullptr;  // the song usage button (2.2091 widget only)
	ax::Sprite* _groove = nullptr;
	ax::Sprite* _bar = nullptr;

	// multi-asset state (+373 m_hasMultiAssets, +374 not all downloaded, +436 m_totalBytes, +424 the download queue,
	// +440 the song whose info is fetched before downloading it)
	bool _hasMultiAssets = false;
	bool _notAllDownloaded = false;
	int _totalBytes = 0;
	struct AssetAction
	{
		int id;
		int type;    // 1 song, 2 SFX
		int fails;
	};
	std::vector<AssetAction> _assetActions;
	int _pendingInfoSongID = 0;

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/CustomSongWidget.inc>
#endif
};
