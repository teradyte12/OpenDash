#pragma once
#include <cstdlib>
#include <cstddef>
#include "axmol/scene/Node.h"

// GD CheckpointObject (a CCNode): one practice checkpoint. PlayLayer::createCheckpoint (0x5141a0) makes it autoreleased,
// m_checkpointArray and PlayerObject::m_pendingCheckpoint retain it. The saved state is its LevelCheckpoint subclass
// (LevelCheckpoint.inl).
class CheckpointObject : public ax::Node
{
public:
	// GD inline create(): an empty checkpoint, autoreleased
	static CheckpointObject* create();
	// GJGameState +0x240 m_currentProgress / +0x238 m_commandIndex at the checkpoint
	int savedCurrentProgress() const;
	int savedCommandIndex() const;
	// GJGameState m_levelTime at the checkpoint
	double savedLevelTime() const;

#ifdef OD_GEODE  // GD API for Geode mods
	// GD m_gameState: the members of the saved GJGameState a checkpoint keeps (read-only)
	struct GDSavedGameState
	{
		const CheckpointObject* object;
		__declspec(property(get = currentProgress)) unsigned int m_currentProgress;
		__declspec(property(get = commandIndex)) unsigned int m_commandIndex;
		__declspec(property(get = levelTime)) double m_levelTime;
		unsigned int currentProgress() const { return static_cast<unsigned int>(object->savedCurrentProgress()); }
		unsigned int commandIndex() const { return static_cast<unsigned int>(object->savedCommandIndex()); }
		double levelTime() const { return object->savedLevelTime(); }
	};
#    include <Geode/opendash/mixin/CheckpointObject.inc>
#endif
};

// PlayLayer +0x3888 m_checkpointArray: a CCArray that retains its checkpoints, oldest first. Laid out as cocos2d 2.2's
// ccArray {num, max, arr} (malloc'd) so the GD API's CCArray shares this storage.
struct CheckpointArray
{
	unsigned int num = 0;
	unsigned int max = 0;
	CheckpointObject** arr = nullptr;
	// the GD API's CCArray over this storage (Geode builds): detachView gives it storage of its own and releases it
	ax::Object* gdView = nullptr;
	inline static void (*detachView)(ax::Object* view) = nullptr;

	CheckpointArray() = default;
	CheckpointArray(const CheckpointArray&) = delete;
	CheckpointArray& operator=(const CheckpointArray&) = delete;
	~CheckpointArray()
	{
		clear();
		if (gdView && detachView) detachView(gdView);
		std::free(arr);
	}

	size_t size() const { return num; }
	bool empty() const { return num == 0; }
	CheckpointObject* front() const { return arr[0]; }
	CheckpointObject* back() const { return arr[num - 1]; }
	CheckpointObject* operator[](size_t i) const { return arr[i]; }
	CheckpointObject** begin() const { return arr; }
	CheckpointObject** end() const { return arr + num; }

	// CCArray::addObject: retains
	void push_back(CheckpointObject* c)
	{
		if (num + 1 > max)
		{
			const unsigned int newMax = max ? max * 2 : 1u;
			arr = static_cast<CheckpointObject**>(std::realloc(arr, newMax * sizeof(CheckpointObject*)));
			max = newMax;
		}
		c->retain();
		arr[num++] = c;
	}
	// removed without a release (the caller owns the reference)
	CheckpointObject* takeFront()
	{
		CheckpointObject* c = arr[0];
		for (unsigned int i = 1; i < num; i++) arr[i - 1] = arr[i];
		num--;
		return c;
	}
	CheckpointObject* takeBack() { return arr[--num]; }
	// CCArray::removeAllObjects
	void clear()
	{
		while (num) arr[--num]->release();
	}
};
static_assert(offsetof(CheckpointArray, num) == 0 && offsetof(CheckpointArray, max) == sizeof(unsigned int) &&
			  offsetof(CheckpointArray, arr) == 2 * sizeof(unsigned int));
