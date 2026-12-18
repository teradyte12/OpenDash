#pragma once

#include <map>
#include <set>
#include <string>
#include <type_traits>
#include <unordered_set>
#include <utility>
#include <vector>

#include "axmol/base/Object.h"

// A GD CCArray / CCDictionary that an OpenDash object owns for the GD API (ProfilePage m_buttons, LevelPage m_dynamicObjects).
// Only the GD API (Geode builds) creates it, and it sets `purge` when it does. OpenDash empties it with clear()
// where GD empties its array, and releases it with the owner.
struct GDArrayRef
{
	ax::Object* array = nullptr;
	// removes every node in the array from its parent and empties the array
	inline static void (*purge)(ax::Object* array) = nullptr;
	// the objects in an array (set by the GD API with the array): game code reads back what a mod did to it
	inline static std::vector<ax::Object*> (*contents)(ax::Object* array) = nullptr;
	// a mod stored an array of its own: the game's list is read back from it at its next use
	bool adopted = false;
	// what the game last put in the container (gdMirror*): objects a mod added are not in it and survive a refresh
	std::vector<ax::Object*> seen;
	std::map<std::string, std::vector<ax::Object*>> seenKeyed;   // per dictionary key

	GDArrayRef() = default;
	GDArrayRef(const GDArrayRef&) = delete;
	GDArrayRef& operator=(const GDArrayRef&) = delete;
	~GDArrayRef()
	{
		if (array)
			array->release();
	}

	void clear()
	{
		if (array && purge)
			purge(array);
	}
};

// Mirrors of the game's own collections into a persistent GD container (a mod keeps the pointer and may write to it).
// A refresh only does something when the game's contents changed since the last one.
template <class Array>
void gdSyncArray(Array* arr, std::vector<ax::Object*>& seen, const std::vector<ax::Object*>& game)
{
	if (seen == game)
		return;
	const std::unordered_set<ax::Object*> was(seen.begin(), seen.end());
	const std::unordered_set<ax::Object*> now(game.begin(), game.end());
	std::vector<ax::Object*> extras;   // added by a mod
	for (auto* o : *arr)
		if (!was.count(o) && !now.count(o))
			extras.push_back(o);
	for (auto* o : extras)
		o->retain();
	arr->removeAllObjects();
	for (auto* o : game)
		arr->addObject(o);
	for (auto* o : extras)
	{
		arr->addObject(o);
		o->release();
	}
	seen = game;
}

// GDArrayRef::contents for arrays of type Array
template <class Array>
void gdSetContents()
{
	GDArrayRef::contents = [](ax::Object* array) {
		std::vector<ax::Object*> out;
		for (auto* o : *static_cast<Array*>(array))
			out.push_back(o);
		return out;
	};
}

// the array of `ref`, made on first use and brought in step with `game`
template <class Array>
Array* gdMirrorArray(GDArrayRef& ref, const std::vector<ax::Object*>& game)
{
	if (!ref.array)
	{
		auto made = Array::create();
		made->retain();
		ref.array = made;
	}
	gdSetContents<Array>();
	auto arr = static_cast<Array*>(ref.array);
	gdSyncArray(arr, ref.seen, game);
	return arr;
}

// an array a mod stores in place of the mirror (GD code makes it itself, create + retain): it takes over that reference,
// is released with the owner and becomes the game's list at its next use (gdReadBackArray)
template <class Array>
void gdAdoptArray(GDArrayRef& ref, Array* arr)
{
	gdSetContents<Array>();
	if (ref.array == arr)
		return;
	if (ref.array)
		ref.array->release();
	ref.array = arr;
	ref.seen.clear();
	ref.adopted = arr != nullptr;
}

// the game's list brought in step with its GD array when a mod changed the array (added, removed, stored its own):
// the array's objects of the list's type, in the array's order
template <class T, class List>
void gdReadBackArray(GDArrayRef& ref, List& game)
{
	if (!ref.array || !GDArrayRef::contents)
		return;
	const auto now = GDArrayRef::contents(ref.array);
	if (!ref.adopted && now == ref.seen)
		return;
	ref.adopted = false;
	game.clear();
	std::vector<ax::Object*> kept;
	for (auto* o : now)
		if (auto* t = dynamic_cast<T*>(o))
		{
			if constexpr (requires { game.pushBack(t); })
				game.pushBack(t);
			else
				game.emplace_back(t);
			kept.push_back(o);
		}
	ref.seen = std::move(kept);
}

template <class Key>
std::string gdKeyString(const Key& key)
{
	if constexpr (std::is_integral_v<Key>)
		return std::to_string(key);
	else
		return key;
}

template <class Key>
auto gdKeyArg(const Key& key)
{
	if constexpr (std::is_integral_v<Key>)
		return static_cast<intptr_t>(key);
	else
		return key;
}

template <class Key>
Key gdKeyFrom(const std::string& text)
{
	if constexpr (std::is_integral_v<Key>)
		return static_cast<Key>(std::stoll(text));
	else
		return text;
}

template <class Dict>
Dict* gdDictOf(GDArrayRef& ref)
{
	if (!ref.array)
	{
		auto made = Dict::create();
		made->retain();
		ref.array = made;
	}
	return static_cast<Dict*>(ref.array);
}

// dictionary key -> object
template <class Dict, class Key>
Dict* gdMirrorDict(GDArrayRef& ref, const std::vector<std::pair<Key, ax::Object*>>& game)
{
	auto dict = gdDictOf<Dict>(ref);
	std::map<std::string, std::vector<ax::Object*>> now;
	for (auto& [key, obj] : game)
	{
		now[gdKeyString(key)] = {obj};
		if (dict->objectForKey(gdKeyArg(key)) != obj)
			dict->setObject(obj, gdKeyArg(key));
	}
	for (auto& [text, objs] : ref.seenKeyed)
		if (!now.count(text) && !objs.empty())
		{
			const auto key = gdKeyArg(gdKeyFrom<Key>(text));
			if (dict->objectForKey(key) == objs.front())
				dict->removeObjectForKey(key);
		}
	ref.seenKeyed = std::move(now);
	return dict;
}

// dictionary key -> array of objects
template <class Dict, class Array, class Key>
Dict* gdMirrorDictArrays(GDArrayRef& ref, const std::vector<std::pair<Key, std::vector<ax::Object*>>>& game)
{
	auto dict = gdDictOf<Dict>(ref);
	std::set<std::string> now;
	for (auto& [key, objs] : game)
	{
		const std::string text = gdKeyString(key);
		now.insert(text);
		auto arr = dynamic_cast<Array*>(dict->objectForKey(gdKeyArg(key)));
		if (!arr)
		{
			arr = Array::create();
			dict->setObject(arr, gdKeyArg(key));
		}
		gdSyncArray(arr, ref.seenKeyed[text], objs);
	}
	for (auto it = ref.seenKeyed.begin(); it != ref.seenKeyed.end();)
	{
		if (now.count(it->first))
		{
			++it;
			continue;
		}
		const auto key = gdKeyArg(gdKeyFrom<Key>(it->first));
		if (auto arr = dynamic_cast<Array*>(dict->objectForKey(key)))
		{
			gdSyncArray(arr, it->second, {});
			if (arr->count() == 0)
				dict->removeObjectForKey(key);
		}
		it = ref.seenKeyed.erase(it);
	}
	return dict;
}
