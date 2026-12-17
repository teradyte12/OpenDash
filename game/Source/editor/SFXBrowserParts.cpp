// SFXBrowser parts: SFXSearchResult, CustomSFXCell, SelectSFXSortLayer
#include "editor/SFXBrowserParts.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>

#include "ButtonSprite.h"
#include "GameManager.h"
#include "GDMenu.h"
#include "LevelEditorLayer.h"
#include "MenuItemSpriteExtra.h"
#include "MsvcQsort.h"
#include "MusicDownloadManager.h"
#include "editor/SFXBrowser.h"
#include "axmol/2d/DrawNode.h"
#include "axmol/2d/Label.h"
#include "axmol/base/Director.h"
#include "axmol/ui/Scale9Sprite.h"
#include "GameToolbox/getTextureString.h"

USING_NS_AX;

namespace
{
	// SFXInfoObject +0x49: set by the folder-name search pass, kept on the objects between searches like GD's
	std::map<const SFXInfo*, bool>& searchFlags()
	{
		static std::map<const SFXInfo*, bool> flags;
		return flags;
	}

	// a folder's child: library ids, or custom ids in the custom tree
	const SFXInfo* childOf(const SFXInfo* folder, int id)
	{
		auto mdm = MusicDownloadManager::getInstance();
		return folder->customID > 0 ? mdm->getCustomSFX(id) : mdm->getSFXObject(id);
	}

	std::string lowerString(std::string s)
	{
		for (char& c : s) c = (char)std::tolower((unsigned char)c);
		return s;
	}

	bool allDigits(const std::string& s)
	{
		for (char c : s)
			if (!std::isdigit((unsigned char)c)) return false;
		return true;
	}

	// sub_14003D160: std::string::compare's sign
	int compareStrings(const std::string& a, const std::string& b)
	{
		const int c = a.compare(b);
		return c < 0 ? -1 : (c > 0 ? 1 : 0);
	}

	// 0x49add0: qsort with the comparator of the sort type; a folder / file pair returns b's folder flag
	void sortObjects(std::vector<const SFXInfo*>& objects, int sortType)
	{
		if (objects.size() < 2)
			return;
		struct Entry
		{
			const SFXInfo* obj;
			std::string lower;   // +0x70
		};
		std::vector<Entry> v;
		v.reserve(objects.size());
		for (const SFXInfo* o : objects) v.push_back({o, o->lowerName()});
		msvcQsort(v, [sortType](const Entry& ea, const Entry& eb) -> int {
			const SFXInfo& a = *ea.obj;
			const SFXInfo& b = *eb.obj;
			if (a.folder != b.folder)
				return b.folder ? 1 : 0;
			switch (sortType)
			{
			case 1: return compareStrings(eb.lower, ea.lower);   // 0x481c90
			case 2: return a.duration - b.duration;              // 0x481cb0
			case 3: return b.duration - a.duration;              // 0x481cd0
			case 4: return b.id - a.id;                          // 0x481c30
			case 5: return a.id - b.id;                          // 0x481c50
			default: return compareStrings(ea.lower, eb.lower);  // 0x481c70
			}
		});
		for (size_t i = 0; i < v.size(); i++) objects[i] = v[i].obj;
	}

	// getFilesMatchingSearch 0x498a90 (audio type 1): the files flagged by the folder pass or whose lower-case name holds
	// the lower-case query
	std::vector<const SFXInfo*> filesMatchingSearch(const std::vector<const SFXInfo*>& objects, const std::string& query)
	{
		const std::string q = lowerString(query);
		std::vector<const SFXInfo*> out;
		for (const SFXInfo* o : objects)
		{
			if (o->folder)
				continue;
			if (searchFlags()[o] || o->lowerName().find(q) != std::string::npos)
				out.push_back(o);
		}
		return out;
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// SFXSearchResult

int SFXSearchResult::folderKey(const SFXInfo* folder)
{
	return folder->customID > 0 ? folder->customID : folder->id;
}

void SFXSearchResult::setFolder(const SFXInfo* folder)
{
	_folderID = folder ? folderKey(folder) : 0;
	_folderCustom = folder && folder->customID > 0;
}

const SFXInfo* SFXSearchResult::folder() const
{
	if (!_folderID)
		return nullptr;
	auto mdm = MusicDownloadManager::getInstance();
	return _folderCustom ? mdm->getCustomSFX(_folderID) : mdm->getSFXObject(_folderID);
}

// 0x49ae70
void SFXSearchResult::updateObjects(int sort)
{
	auto mdm = MusicDownloadManager::getInstance();
	// view 0, an all-digit query: the entry with that id alone
	if (view == 0 && !query.empty() && allDigits(query))
	{
		if (const SFXInfo* o = mdm->getSFXObject(std::atoi(query.c_str())))
		{
			objects = {o};
			return;
		}
	}
	sortType = sort;
	std::vector<const SFXInfo*> result;
	if (view != 1 && view != 2 && view != 3)
	{
		const SFXInfo* root = folder();
		const bool allFiles = !root || (!query.empty() && view == 0 && root->id == 1);
		if (allFiles)
		{
			// getAllSFXObjects 0x490bb0: every file, in the library's order
			for (int id : mdm->sfxFileOrder())
				if (const SFXInfo* o = mdm->getSFXObject(id); o && !o->folder) result.push_back(o);
		}
		else if (query.empty())
		{
			for (int id : root->children)
				if (const SFXInfo* o = childOf(root, id)) result.push_back(o);
		}
		else
		{
			// every file below the folder: folders go on a stack, files into the result
			std::vector<const SFXInfo*> stack{root};
			while (!stack.empty())
			{
				const SFXInfo* f = stack.back();
				stack.pop_back();
				for (int id : f->children)
					if (const SFXInfo* o = childOf(f, id)) (o->folder ? stack : result).push_back(o);
			}
		}
		if (!query.empty())
		{
			for (const SFXInfo* o : result) searchFlags()[o] = false;
			// "Search Folders" (gv 0147): a file below a folder whose name holds the query matches too
			if (GameManager::getInstance()->getGameVariable("0147") && root)
			{
				const std::string q = lowerString(query);
				std::vector<const SFXInfo*> stack{root};
				while (!stack.empty())
				{
					const SFXInfo* f = stack.back();
					stack.pop_back();
					const bool matched = searchFlags()[f] || f->lowerName().find(q) != std::string::npos;
					for (int id : f->children)
					{
						const SFXInfo* o = childOf(f, id);
						if (!o)
							continue;
						searchFlags()[o] = matched;
						if (o->folder)
							stack.push_back(o);
					}
				}
			}
			result = filesMatchingSearch(result, query);
		}
		sortObjects(result, sort);
		objects = std::move(result);
		return;
	}
	if (view == 1)
	{
		// favourites: the library's MDLM_004 (+0x290), then the custom SFX of MDLM_011 (+0x2d0), files only
		for (int id : mdm->savedSet("MDLM_004"))
			if (const SFXInfo* o = mdm->getSFXObject(id); o && !o->folder) result.push_back(o);
		for (int id : mdm->savedSet("MDLM_011"))
			if (const SFXInfo* o = id > 0 ? mdm->getCustomSFX(id) : nullptr; o && !o->folder) result.push_back(o);
	}
	else if (view == 2)
	{
		// recent: +0x348 (MDLM_006), newest first: the custom entry, else the library sound
		for (const auto& [id, custom] : mdm->recentSFX())
		{
			const SFXInfo* o = mdm->customSFXForIDs(id, custom, "");
			if (!o)
				o = mdm->getSFXObject(id);
			if (o && !o->folder)
				result.push_back(o);
		}
	}
	else
	{
		// this level: the objects refreshLevelIDList found, else the ids
		if (hasLevelObjects)
			result = levelObjects;
		else
			for (int id : levelSFX)
				if (const SFXInfo* o = mdm->getSFXObject(id); o && !o->folder) result.push_back(o);
	}
	if (!query.empty())
	{
		for (const SFXInfo* o : result) searchFlags()[o] = false;
		result = filesMatchingSearch(result, query);
	}
	if (view != 2)
		sortObjects(result, sort);
	objects = std::move(result);
}

// 0x49b930
int SFXSearchResult::getSelectedPage(int id, int amount) const
{
	if (amount <= 0)
		return 0;
	int index = 0;
	for (size_t i = 0; i < objects.size(); i++)
	{
		// view 4: the custom id; others: the custom id when set, else the sound (view 0: always the sound)
		const SFXInfo* o = objects[i];
		const int key = view == 4 ? o->customID : (view != 0 && o->customID > 0 ? o->customID : o->id);
		if (key == id)
		{
			index = (int)i;
			break;
		}
	}
	return (int)std::floor((float)(index / amount));
}

// 0x61b8a0: the objects of the (sfxID, customID) pairs of the level's SFX triggers (LevelEditorLayer 0x3f39e0, ordered):
// a custom pair's entry (the tree's, else one named by the level's kA59), else the library file; each once
void SFXSearchResult::refreshLevelIDList()
{
	levelSFX.clear();
	levelObjects.clear();
	hasLevelObjects = false;
	auto editor = GameManager::getInstance()->m_levelEditorLayer;
	if (!editor)
		return;
	auto mdm = MusicDownloadManager::getInstance();
	const auto names = editor->levelSFXNames();
	for (const auto& [sfxID, customID] : editor->sfxIDPairs())
	{
		const SFXInfo* o = nullptr;
		if (customID > 0)
		{
			auto it = names.find({customID, sfxID});   // LevelSettingsObject 0x40d2d0
			o = mdm->customSFXForIDs(sfxID, customID, it == names.end() ? std::string() : it->second);
		}
		if (!o)
			o = mdm->getSFXObject(sfxID);
		if (o && !o->folder && std::find(levelObjects.begin(), levelObjects.end(), o) == levelObjects.end())
			levelObjects.push_back(o);
	}
	hasLevelObjects = true;
}

// ---------------------------------------------------------------------------------------------------------------------
// CustomSFXCell

CustomSFXCell* CustomSFXCell::create(SFXBrowser* browser, const SFXInfo& object, int index, bool compact, float width, float height)
{
	auto ret = new (std::nothrow) CustomSFXCell();
	if (!ret || !ret->ui::Widget::init())
	{
		AX_SAFE_DELETE(ret);
		return nullptr;
	}
	ret->autorelease();
	ret->_browser = browser;
	ret->_compact = compact;
	ret->_width = width;
	ret->_height = height;
	ret->setContentSize({width, height});
	ret->_bg = LayerColor::create(Color32(0, 0, 0, 255), width, height);
	ret->addChild(ret->_bg, -1);
	ret->_mainLayer = Node::create();
	ret->addChild(ret->_mainLayer);
	ret->loadFromObject(object);
	ret->updateBGColor(index);

	// draw (0x1487a0): black (alpha 75) lines along the top and bottom edges
	auto lines = DrawNode::create();
	const Color lineColor(Color32(0, 0, 0, 75));
	float px = 1.f;
	if (auto view = Director::getInstance()->getRenderView())
		px = 1.f / std::max(0.01f, view->getScaleY());
	lines->drawLine({1.f, height}, {width - 1.f, height}, lineColor, px, DrawNode::EndType::Butt, DrawNode::EndType::Butt);
	lines->drawLine({1.f, 0.f}, {width - 1.f, 0.f}, lineColor, px, DrawNode::EndType::Butt, DrawNode::EndType::Butt);
	ret->addChild(lines, 5);
	return ret;
}

CustomSFXCell::~CustomSFXCell() = default;

// 0x150920
void CustomSFXCell::loadFromObject(const SFXInfo& object)
{
	_mainLayer->removeAllChildrenWithCleanup(true);
	_object = std::make_unique<SFXInfo>(object);
	_sfxID = object.id;
	_folder = object.folder;
	SFXInfo copy = object;
	auto widget = CustomSFXWidget::create(&copy, this, true, false, false, false, _compact, true, _browser->allowsCustomSFXActions());
	_mainLayer->addChild(widget, 2);
	widget->setPosition({_width * 0.5f, _height * 0.5f});
	_selected = object.id == getActiveSFXID() && object.customID == getActiveCustomSFXID();
	_customSelected = object.customID > 0 && isCustomEntrySelected(object.customID);
}

// 0x150c00
void CustomSFXCell::updateBGColor(int index)
{
	Color32 c;
	if (!_compact)
		c = (index & 1) ? Color32(50, 50, 50, 255) : Color32(75, 75, 75, 255);
	else if (_object && _object->id == getActiveSFXID() && _object->customID == getActiveCustomSFXID())
		c = Color32(200, 140, 50, 255);
	else
		c = (index & 1) ? Color32(100, 100, 100, 255) : Color32(75, 75, 75, 255);
	_bg->setColor(c);
	_bg->setOpacity(255);
}

void CustomSFXCell::sfxObjectSelected(SFXInfoObject*)
{
	if (_browser)
		_browser->cellPerformedAction(this, 1);
}

int CustomSFXCell::getActiveSFXID()
{
	return _browser ? _browser->getSelectedCellIdx() : 0;
}

int CustomSFXCell::getActiveCustomSFXID()
{
	return _browser ? _browser->getSelectedCellCustomIdx() : 0;
}

// 0x150ac0 / 0x150b00 / 0x150b40: the browser's actions 7 (add to a folder), 6 (rename), 8 (select)
void CustomSFXCell::sfxAddToFolder(SFXInfoObject*)
{
	if (_browser)
		_browser->cellPerformedAction(this, 7);
}

void CustomSFXCell::sfxEditCustomObject(SFXInfoObject*)
{
	if (_browser)
		_browser->cellPerformedAction(this, 6);
}

void CustomSFXCell::sfxToggleCustomSelect(SFXInfoObject*)
{
	if (_browser)
		_browser->cellPerformedAction(this, 8);
}

bool CustomSFXCell::isCustomEntrySelected(int id)
{
	return _browser && _browser->isCustomIDSelected(id);
}

bool CustomSFXCell::inCustomSFXTree()
{
	return _browser && _browser->inCustomSFXTree();
}

bool CustomSFXCell::showsSFXInfoButton()
{
	return _browser && _browser->showsSFXInfoButton();
}

// ---------------------------------------------------------------------------------------------------------------------
// SelectSFXSortLayer

SelectSFXSortLayer* SelectSFXSortLayer::create(int sortType)
{
	auto ret = new (std::nothrow) SelectSFXSortLayer();
	if (ret && ret->init(sortType))
	{
		ret->autorelease();
		return ret;
	}
	AX_SAFE_DELETE(ret);
	return nullptr;
}

// 0x620b60
bool SelectSFXSortLayer::init(int sortType)
{
	if (!PopupLayer::init())
		return false;
	setOpacity(150);
	_sortType = sortType;
	const Vec2 win = Director::getInstance()->getVisibleSize();
	const float cx = win.x * 0.5f, cy = win.y * 0.5f;

	auto bg = ui::Scale9Sprite::create(GameToolbox::getTextureString("GJ_square01.png"), Rect(0.f, 0.f, 80.f, 80.f));
	bg->setContentSize({360.f, 240.f});
	_mainLayer->addChild(bg, -1);
	bg->setPosition(cx, cy);

	auto title = Label::createWithBMFont(GameToolbox::getTextureString("bigFont.fnt"), "Select Sorting");
	title->setPosition(cx, cy + 120.f - 20.f);
	_mainLayer->addChild(title);
	title->setScale(0.8f);

	auto menu = GDMenu::create();
	_buttonMenu = menu;
	_mainLayer->addChild(menu, 10);
	auto close = MenuItemSpriteExtra::create("GJ_closeBtn_001.png", [this](Node*) { onClose(); });
	menu->addChild(close);
	close->setSizeMult(1.6f);
	close->setPosition(menu->convertToNodeSpace(Vec2(cx - 180.f + 10.f, cy + 120.f - 10.f)));

	const Vec2 origin = menu->convertToNodeSpace(Vec2(cx, cy + 30.f + 15.f));
	static const char* captions[] = {"A-Z", "Z-A", "Shortest", "Longest", "Newest", "Oldest"};
	for (int i = 0; i <= 5; i++)
	{
		auto spr = ButtonSprite::create(captions[i], 60, 0, 0.5f, true, GameToolbox::getTextureString("bigFont.fnt"),
										GameToolbox::getTextureString(i == _sortType ? "GJ_button_02.png" : "GJ_button_05.png"), 30.f);
		auto item = MenuItemSpriteExtra::create(spr, [this](Node* sender) { onSelect(sender); });
		item->setTag(i);
		menu->addChild(item);
		item->setPosition(origin + Vec2((float)(i % 2) * 100.f - 100.f + 50.f, std::floor((float)(i / 2)) * -60.f));
	}
	_noElasticity = true;
	return true;
}

// 0x621200
void SelectSFXSortLayer::onSelect(Node* sender)
{
	_sortType = sender->getTag();
	if (_delegate)
		_delegate->sortSelectClosed(this);
	close();
}

// 0x99f60
void SelectSFXSortLayer::onClose()
{
	close();
}
