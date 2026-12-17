// GD 2.2091 MusicDownloadManager's custom SFX: the user's folders of named references to library sounds (+0x398 dictionary,
// keyed by custom id), their save string (MDLM_010), favourites (MDLM_011) and a level's names for them (kA59).
#include "MusicDownloadManager.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fmt/printf.h>

#include "GameLevelManager.h"
#include "GameManager.h"
#include "GameToolbox/rand.h"

namespace
{
	// sub_1401c5360: the fields between the separator; a final empty field is dropped ("" gives none)
	std::vector<std::string> gdSplit(const std::string& s, char sep)
	{
		std::vector<std::string> out;
		size_t p = 0;
		for (;;)
		{
			const size_t q = s.find(sep, p);
			std::string part = s.substr(p, q == std::string::npos ? std::string::npos : q - p);
			if (!part.empty() || p != s.size())
				out.push_back(std::move(part));
			if (q == std::string::npos)
				break;
			p = q + 1;
		}
		return out;
	}

	// 0x486190: spaces off both ends
	std::string trimSpaces(const std::string& s)
	{
		size_t a = 0, b = s.size();
		while (a < b && s[a] == ' ') ++a;
		while (b > a && s[b - 1] == ' ') --b;
		return s.substr(a, b - a);
	}

	// 0x4680a0: ZipUtils::base64URLDecode of a non-empty string
	std::string decodeName(const std::string& s)
	{
		return s.empty() ? s : GameLevelManager::decodeDescription(s);
	}

	std::string encodeName(const std::string& s)
	{
		return s.empty() ? s : GameLevelManager::encodeDescription(s);
	}

	// 0x486b20: '/' separated base64URL parts, decoded and joined with " / "
	std::string decodePath(const std::string& s)
	{
		std::string out;
		for (const std::string& part : gdSplit(s, '/'))
		{
			if (!out.empty())
				out += " / ";
			out += decodeName(part);
		}
		return out;
	}

	bool validCustomID(int id)
	{
		return (unsigned)(id - 2) <= 0xFFFFFDu;   // 2 .. 0xFFFFFF
	}
}

// --- the dictionary ---

void MusicDownloadManager::loadCustomSFX()
{
	if (_customLoaded)
		return;
	_customLoaded = true;
	// 0x48a760: MDLM_010 = "1|<next id>|<folders>|<files>"
	const std::string data = savedString("MDLM_010");
	if (data.empty())
		return;
	const auto parts = gdSplit(data, '|');
	if (parts.size() < 3 || std::atoi(parts[0].c_str()) > 1)
		return;
	const bool existed = _customCreated;
	int imported = 0, existing = 0;
	importCustomSFX(data, "", false, imported, existing);
	customSFXRoot();
	const int next = std::atoi(parts[1].c_str());
	if ((unsigned)(next - 3) <= 0xFFFFFCu && (!existed || next > _customSeed))
		_customSeed = next;
	refreshCustomSFX();
}

// the game saves MDLM_010 (0x48a970: the whole tree) with its other keys
void MusicDownloadManager::saveCustomSFX()
{
	savedString("MDLM_010") = serializeCustomSFX({});
	saveStateSoon();
}

// 0x48a280: the files' size and duration from the library
void MusicDownloadManager::refreshCustomSFX()
{
	for (auto& [id, obj] : _customSFX)
	{
		if (obj.folder)
			continue;
		if (const SFXInfo* lib = getSFXObject(obj.id))
		{
			obj.size = lib->size;
			obj.duration = lib->duration;
		}
	}
}

// 0x485a30
const SFXInfo* MusicDownloadManager::customSFXRoot()
{
	if (!_customCreated)
	{
		_customCreated = true;
		SFXInfo root;
		root.id = 1;
		root.name = "Custom";
		root.folder = true;
		root.customID = 1;
		_customSFX[1] = root;
		_customOrder.push_back(1);
		if (_customSeed <= 2)
		{
			const int hi = GameToolbox::crand() << 15;
			_customSeed = (hi | GameToolbox::crand()) % 7900000 + 100000;
		}
	}
	return &_customSFX[1];
}

const SFXInfo* MusicDownloadManager::getCustomSFX(int customID)
{
	loadCustomSFX();
	auto it = _customSFX.find(customID);
	return it == _customSFX.end() ? nullptr : &it->second;
}

SFXInfo* MusicDownloadManager::customFolderFor(int customID)
{
	auto it = _customSFX.find(customID);
	if (customID <= 0 || it == _customSFX.end())
		return nullptr;
	if (it->second.folder)
		return &it->second;
	auto parent = _customSFX.find(it->second.folderID);
	if (it->second.folderID <= 0 || parent == _customSFX.end() || !parent->second.folder)
		return nullptr;
	return &parent->second;
}

const SFXInfo* MusicDownloadManager::getCustomSFXFolder(int customID)
{
	loadCustomSFX();
	return customFolderFor(customID);
}

bool MusicDownloadManager::isRegisteredCustomSFX(const SFXInfo& obj)
{
	if (obj.customID <= 0)
		return false;
	const SFXInfo* reg = getCustomSFX(obj.customID);
	return reg && reg->folder == obj.folder && reg->id == obj.id;
}

const std::vector<int>& MusicDownloadManager::customSFXOrder()
{
	loadCustomSFX();
	return _customOrder;
}

// 0x486290
const SFXInfo* MusicDownloadManager::createCustomSFXFolder(const std::string& name, int parentID, int wantedID)
{
	loadCustomSFX();
	SFXInfo* parent = customFolderFor(parentID);
	if (!parent)
		parent = &_customSFX[customSFXRoot()->customID];
	std::string n = trimSpaces(name);
	if (n.empty())
		n = "New Folder";
	int id = wantedID;
	if (!validCustomID(id) || _customSFX.contains(id))
	{
		while (_customSeed > 0 && _customSFX.contains(_customSeed)) ++_customSeed;
		id = _customSeed;
		_customSeed = id + 1;
	}
	SFXInfo obj;
	obj.id = id;
	obj.name = n;
	obj.folderID = parent->customID;
	obj.folder = true;
	obj.customID = id;
	const int parentKey = parent->customID;
	_customSFX[id] = obj;
	_customOrder.push_back(id);
	_customSFX[parentKey].children.push_back(id);
	return &_customSFX[id];
}

// 0x486430
const SFXInfo* MusicDownloadManager::createCustomSFX(int sfxID, int parentID, const std::string& name, int wantedID)
{
	loadCustomSFX();
	SFXInfo* parent = customFolderFor(parentID);
	if (!parent)
		parent = &_customSFX[customSFXRoot()->customID];
	const SFXInfo* lib = getSFXObject(sfxID);
	std::string n = trimSpaces(name);
	if (n.empty())
		n = lib ? lib->name : fmt::sprintf("SFX %i", sfxID);
	int id = wantedID;
	if (!validCustomID(id) || _customSFX.contains(id))
	{
		while (_customSeed > 0 && _customSFX.contains(_customSeed)) ++_customSeed;
		id = _customSeed;
		_customSeed = id + 1;
	}
	SFXInfo obj;
	obj.id = sfxID;
	obj.name = n;
	obj.folderID = parent->customID;
	obj.size = lib ? lib->size : 0;
	obj.duration = lib ? lib->duration : 0;
	obj.customID = id;
	const int parentKey = parent->customID;
	_customSFX[id] = obj;
	_customOrder.push_back(id);
	_customSFX[parentKey].children.push_back(id);
	return &_customSFX[id];
}

// 0x486700
const SFXInfo* MusicDownloadManager::customSFXForIDs(int sfxID, int customID, const std::string& name)
{
	if (sfxID <= 0 || customID <= 0)
		return nullptr;
	if (const SFXInfo* reg = getCustomSFX(customID); reg && !reg->folder && reg->id == sfxID)
		return reg;
	if (name.empty())
		return nullptr;
	const SFXInfo* lib = getSFXObject(sfxID);
	SFXInfo& obj = _customTemp[{sfxID, customID, name}];
	const size_t slash = name.rfind('/');
	// 0x4868c0: the part after the last '/', decoded
	obj.id = sfxID;
	obj.name = decodeName(slash == std::string::npos ? name : name.substr(slash + 1));
	obj.folderID = 0;
	obj.size = lib ? lib->size : 0;
	obj.duration = lib ? lib->duration : 0;
	obj.customID = customID;
	obj.sharedPath = slash == std::string::npos ? std::string() : decodePath(name.substr(0, slash));
	return &obj;
}

// 0x48a030
void MusicDownloadManager::deleteCustomSFX(int customID)
{
	loadCustomSFX();
	if (customID <= 1)
		return;
	auto it = _customSFX.find(customID);
	if (it == _customSFX.end())
		return;
	if (SFXInfo* parent = customFolderFor(it->second.folderID))
	{
		auto& c = parent->children;
		if (auto pos = std::find(c.begin(), c.end(), customID); pos != c.end())
			c.erase(pos);
	}
	if (it->second.folder)
	{
		const std::vector<int> children = it->second.children;
		for (int child : children) deleteCustomSFX(child);
	}
	savedSet("MDLM_011").erase(customID);
	// the recent (sfx id, custom id) pairs of the entry
	auto& recent = savedList("MDLM_006");
	for (size_t i = 0; i + 1 < recent.size();)
	{
		if (recent[i + 1] == customID)
			recent.erase(recent.begin() + (long)i, recent.begin() + (long)i + 2);
		else
			i += 2;
	}
	_customSFX.erase(customID);
	std::erase(_customOrder, customID);
	saveCustomSFX();
}

// 0x489ec0
bool MusicDownloadManager::moveCustomSFX(int customID, int folderID)
{
	loadCustomSFX();
	if (customID <= 1)
		return false;
	auto it = _customSFX.find(customID);
	auto target = folderID > 0 ? _customSFX.find(folderID) : _customSFX.end();
	if (it == _customSFX.end() || target == _customSFX.end() || !target->second.folder)
		return false;
	SFXInfo& obj = it->second;
	if (obj.folderID == folderID)
		return true;
	if (obj.folder)
	{
		// not into itself or a folder below it
		const SFXInfo* f = &target->second;
		for (int i = 0; f && f->customID != 1 && i < 100; i++)
		{
			if (f == &obj)
				return false;
			auto p = f->folderID > 0 ? _customSFX.find(f->folderID) : _customSFX.end();
			f = p == _customSFX.end() ? nullptr : &p->second;
		}
	}
	if (SFXInfo* parent = customFolderFor(obj.folderID))
	{
		auto& c = parent->children;
		if (auto pos = std::find(c.begin(), c.end(), customID); pos != c.end())
			c.erase(pos);
	}
	target->second.children.push_back(customID);
	obj.folderID = folderID;
	saveCustomSFX();
	return true;
}

void MusicDownloadManager::renameCustomSFX(int customID, const std::string& name)
{
	loadCustomSFX();
	auto it = _customSFX.find(customID);
	const std::string n = trimSpaces(name);
	if (it == _customSFX.end() || n.empty())
		return;
	it->second.name = n;
	saveCustomSFX();
}

// 0x485fc0
std::string MusicDownloadManager::customSFXFolderPath(int customID)
{
	loadCustomSFX();
	std::string out;
	const SFXInfo* folder = customFolderFor(customID);
	if (!folder)
		return out;
	const SFXInfo* f = customFolderFor(folder->folderID);
	for (int i = 0; f && i < 10; i++)
	{
		out.insert(0, " \\ ");
		out.insert(0, f->name);
		f = customFolderFor(f->folderID);
	}
	return out;
}

// 0x486d70
std::string MusicDownloadManager::customSFXSharedName(const SFXInfo& obj)
{
	loadCustomSFX();
	std::string out = encodeName(obj.name);
	auto it = obj.folderID > 0 ? _customSFX.find(obj.folderID) : _customSFX.end();
	for (int i = 0; it != _customSFX.end() && it->second.customID != 1 && i < 10; i++)
	{
		out.insert(0, "/");
		out.insert(0, encodeName(it->second.name));
		const int parent = it->second.folderID;
		if (parent <= 0)
			break;
		it = _customSFX.find(parent);
	}
	return out;
}

// 0x487120
std::string MusicDownloadManager::customSFXDisplayPath(const SFXInfo& obj)
{
	const std::string shared = customSFXSharedName(obj);
	const size_t slash = shared.rfind('/');
	std::string out = customSFXRoot()->name;
	if (slash != std::string::npos)
		out += " / " + decodePath(shared.substr(0, slash));
	return out;
}

// 0x48a310 (0x485e10: an empty set, -1 or 1 = every entry, else the listed folders and everything below them)
std::string MusicDownloadManager::serializeCustomSFX(const std::set<int>& shared)
{
	loadCustomSFX();
	if (!_customCreated)
		return "";
	const bool all = shared.empty() || shared.contains(-1) || shared.contains(1);
	std::set<int> keep;
	if (!all)
	{
		for (int id : shared)
		{
			auto it = _customSFX.find(id);
			if (it == _customSFX.end() || !it->second.folder)
				continue;
			// 0x485b30
			std::vector<const SFXInfo*> stack{&it->second};
			keep.insert(id);
			while (!stack.empty())
			{
				const SFXInfo* f = stack.back();
				stack.pop_back();
				for (int c : f->children)
				{
					auto ci = _customSFX.find(c);
					if (ci == _customSFX.end())
						continue;
					keep.insert(ci->second.customID);
					if (ci->second.folder)
						stack.push_back(&ci->second);
				}
			}
		}
		if (keep.empty())
			return "";
	}
	std::string folders, files;
	for (int id : _customOrder)
	{
		const SFXInfo& obj = _customSFX[id];
		if (obj.customID == 1 || (!all && !keep.contains(obj.customID)))
			continue;
		const std::string name = encodeName(obj.name);
		if (obj.folder)
		{
			if (!folders.empty())
				folders += ";";
			folders += fmt::sprintf("%i,%i,", obj.customID, obj.folderID) + name;
		}
		else
		{
			if (!files.empty())
				files += ";";
			files += fmt::sprintf("%i,%i,%i,", obj.customID, obj.folderID, obj.id) + name;
		}
	}
	return fmt::sprintf("1|%i|", _customSeed) + folders + "|" + files;
}

// 0x488250
void MusicDownloadManager::importCustomSFX(const std::string& data, const std::string& folderName, bool replace, int& imported, int& existing)
{
	imported = 0;
	existing = 0;
	if (data.empty())
		return;
	const auto parts = gdSplit(data, '|');
	if (parts.size() < 3 || std::atoi(parts[0].c_str()) > 1)
		return;
	std::vector<SFXInfo> entries;
	int badID = -2;
	for (const std::string& e : gdSplit(parts[2], ';'))
	{
		const auto f = gdSplit(e, ',');
		if (f.size() < 3)
			continue;
		SFXInfo obj;
		obj.customID = std::atoi(f[0].c_str());
		obj.folderID = std::atoi(f[1].c_str());
		obj.name = decodeName(f[2]);
		obj.folder = true;
		if (obj.name.empty())
			continue;
		if (!validCustomID(obj.customID))
			obj.customID = badID--;
		entries.push_back(std::move(obj));
	}
	if (parts.size() > 3)
		for (const std::string& e : gdSplit(parts[3], ';'))
		{
			const auto f = gdSplit(e, ',');
			if (f.size() < 4)
				continue;
			SFXInfo obj;
			obj.customID = std::atoi(f[0].c_str());
			obj.folderID = std::atoi(f[1].c_str());
			obj.id = std::atoi(f[2].c_str());
			obj.name = decodeName(f[3]);
			if (obj.id <= 0)
				continue;
			if (!validCustomID(obj.customID))
				obj.customID = badID--;
			entries.push_back(std::move(obj));
		}
	if (entries.empty())
		return;
	_customLoaded = true;   // (loading calls this)
	std::string folder = folderName;
	if (replace)
	{
		const std::vector<int> children = customSFXRoot()->children;
		for (int c : children) deleteCustomSFX(c);
		folder.clear();
	}
	mergeCustomSFX(std::move(entries), folder, imported, existing);
	saveCustomSFX();
}

// 0x487d30: entries whose parent comes later wait for it while rounds still place something
void MusicDownloadManager::mergeCustomSFX(std::vector<SFXInfo> entries, const std::string& folderName, int& imported, int& existing)
{
	customSFXRoot();
	std::set<int> entryIDs;
	for (const SFXInfo& e : entries) entryIDs.insert(e.customID);
	std::map<int, int> placed;   // entry id -> custom id
	const SFXInfo* newFolder = nullptr;
	bool defer = true;
	while (!entries.empty())
	{
		std::vector<SFXInfo> later;
		for (const SFXInfo& e : entries)
		{
			const bool file = e.id > 0;
			if (e.customID > 1)
				if (auto it = _customSFX.find(e.customID); it != _customSFX.end() && it->second.folder != file &&
														   (file ? it->second.id == e.id : it->second.name == e.name))
				{
					placed[e.customID] = e.customID;
					++existing;
					continue;
				}
			int parent = 0;
			if (auto p = placed.find(e.folderID); p != placed.end())
				parent = p->second;
			else if (defer && entryIDs.contains(e.folderID))
			{
				later.push_back(e);
				continue;
			}
			else if (auto f = e.folderID > 1 ? _customSFX.find(e.folderID) : _customSFX.end(); f != _customSFX.end() && f->second.folder)
				parent = e.folderID;
			if (parent <= 0)
			{
				if (!folderName.empty())
				{
					if (!newFolder)
						newFolder = createCustomSFXFolder(folderName, 1, 0);
					parent = newFolder->customID;
				}
				else
					parent = 1;
			}
			const SFXInfo* obj = file ? createCustomSFX(e.id, parent, e.name, e.customID) : createCustomSFXFolder(e.name, parent, e.customID);
			placed[e.customID] = obj->customID;
			++imported;
		}
		if (later.size() == entries.size())
			defer = false;
		entries = std::move(later);
	}
}

// 0x488ba0: each name "folder/.../name" (base64URL parts) becomes folders and a file
void MusicDownloadManager::importLevelSFXNames(const LevelSFXNames& names, const std::string& folderName, int& imported, int& existing)
{
	imported = 0;
	existing = 0;
	loadCustomSFX();
	std::vector<SFXInfo> entries;
	std::map<std::string, int> folders;   // path -> entry id
	int nextID = -2;
	for (const auto& [key, name] : names)
	{
		const int customID = key.first, sfxID = key.second;
		if (!validCustomID(customID) || sfxID <= 0 || name.empty())
			continue;
		if (auto it = _customSFX.find(customID); it != _customSFX.end() && !it->second.folder && it->second.id == sfxID)
		{
			++existing;
			continue;
		}
		const auto parts = gdSplit(name, '/');
		if (parts.empty())
			continue;
		int parent = 0;
		std::string path;
		for (size_t i = 0; i + 1 < parts.size(); i++)
		{
			if (!path.empty())
				path += "/";
			path += parts[i];
			if (auto f = folders.find(path); f != folders.end())
			{
				parent = f->second;
				continue;
			}
			SFXInfo folder;
			folder.customID = nextID;
			folder.folderID = parent;
			folder.folder = true;
			folder.name = decodeName(parts[i]);
			entries.push_back(folder);
			folders[path] = nextID;
			parent = nextID--;
		}
		SFXInfo file;
		file.customID = customID;
		file.folderID = parent;
		file.id = sfxID;
		file.name = decodeName(parts.back());
		entries.push_back(std::move(file));
	}
	if (entries.empty())
		return;
	mergeCustomSFX(std::move(entries), folderName, imported, existing);
	saveCustomSFX();
}

// 0x487a60: "customID:sfxID:name" entries, '|' separated, at most 1000
void MusicDownloadManager::decodeLevelSFXNames(const std::string& data, LevelSFXNames& names, bool merge)
{
	if (!merge)
		names.clear();
	if (data.empty())
		return;
	for (const std::string& e : gdSplit(data, '|'))
	{
		if (names.size() >= 1000)
			break;
		const auto f = gdSplit(e, ':');
		if (f.size() < 3)
			continue;
		const int customID = std::atoi(f[0].c_str());
		const int sfxID = std::atoi(f[1].c_str());
		if (customID <= 0 || sfxID <= 0 || f[2].empty())
			continue;
		if (merge && names.contains({customID, sfxID}))
			continue;
		names[{customID, sfxID}] = f[2];
	}
}

// 0x4877f0
std::string MusicDownloadManager::encodeLevelSFXNames(const LevelSFXNames& names)
{
	std::string out;
	for (const auto& [key, name] : names)
	{
		if (!out.empty())
			out += "|";
		out += fmt::sprintf("%d:%d:", key.first, key.second) + name;
	}
	return out;
}

// 0x4872c0 (0x486fc0: an entry is shared when a folder above it is listed, or the list holds -1 or 1)
void MusicDownloadManager::buildLevelSFXNames(LevelSFXNames& names, const std::vector<std::pair<int, int>>& pairs, const std::set<int>* shared)
{
	loadCustomSFX();
	auto isShared = [&](const SFXInfo& obj) {
		if (shared->empty())
			return false;
		if (shared->contains(-1) || shared->contains(1))
			return true;
		auto it = obj.folderID > 0 ? _customSFX.find(obj.folderID) : _customSFX.end();
		for (int i = 0; it != _customSFX.end() && i < 100; i++)
		{
			if (shared->contains(it->second.customID))
				return true;
			if (it->second.folderID <= 0)
				return false;
			it = _customSFX.find(it->second.folderID);
		}
		return false;
	};
	LevelSFXNames out;
	for (const auto& [sfxID, customID] : pairs)
	{
		if ((int)out.size() >= 1000)
			break;
		if (customID <= 0 || sfxID <= 0 || out.contains({customID, sfxID}))
			continue;
		auto it = _customSFX.find(customID);
		if (it != _customSFX.end() && !it->second.folder && it->second.id == sfxID)
		{
			if (!shared || isShared(it->second))
				out[{customID, sfxID}] = customSFXSharedName(it->second);
		}
		else if (auto old = names.find({customID, sfxID}); old != names.end())
			out[old->first] = old->second;
	}
	names = std::move(out);
}
