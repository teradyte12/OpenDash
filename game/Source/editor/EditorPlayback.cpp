// The editor's music button (GD 2.2091): LevelTools' speed-object timeline over DrawGridLayer's speed objects, the grid's
// playback clock and line, EditorUI::onPlayback / updatePlaybackBtn.
#include "LevelEditorLayer.h"
#include "editor/EditorUI.h"
#include "editor/GDObjectCode.h"
#include "GJGameLevel.h"
#include "GameToolbox/rand.h"
#include "MenuItemSpriteExtra.h"
#include "axmol/2d/SpriteFrameCache.h"

#include <algorithm>
#include <cmath>
#include <map>

using namespace ax;

namespace
{
// LevelTools' globals: dword_1408FE4F8 (the last time warp walked), byte_14090BD0C (reversed), byte_1409097DF (vertical)
float s_timeWarp = 1.f;
bool s_reversed = false;
bool s_vertical = false;

// LevelTools::posForTimeInternal / timeForPos: a start speed or speed object type (1 slow, 2 fast, 3 faster, 4 fastest)
float speedValue(int s)
{
	switch (s)
	{
	case 1: return 251.16008f;
	case 2: return 387.42014f;
	case 3: return 468.00015f;
	case 4: return 576.00018f;
	default: return 311.58011f;
	}
}

// the speed object fields (EffectGameObject, 2.2091)
short speedType(const gdobj::GDObj& o) { return o.f<short>(0x706); }
Vec2 speedPos(const gdobj::GDObj& o) { return o.f<Vec2>(0x708); }

// a -5 (teleport): its target (+0x77c) - its position, either axis dropped by +0x771 / +0x772
Vec2 teleportDelta(const gdobj::GDObj& o)
{
	Vec2 d = o.f<Vec2>(0x77c) - speedPos(o);
	if (o.f<bool>(0x771)) d.x = 0.f;
	if (o.f<bool>(0x772)) d.y = 0.f;
	return d;
}

// a -4 (rotate) that turns the gameplay: +0x740 move direction 3 / 4 vertical, +0x744 1 / 3 reversed
void applyRotate(const gdobj::GDObj& o)
{
	if (o.f<bool>(0x755)) return;
	const int move = o.f<int>(0x740);
	s_vertical = move == 3 || move == 4;
	const int ground = o.f<int>(0x744);
	s_reversed = ground == 1 || ground == 3;
}

// the part of the step from `cur` to the object that counts: along the current direction only, never backwards
void clampStep(float& dx, float& dy)
{
	if (s_reversed)
	{
		if (!s_vertical) dx = std::fmin(0.f, dx);
		else dy = std::fmax(0.f, dy);
	}
	else
	{
		if (!s_vertical) dx = std::fmax(0.f, dx);
		else dy = std::fmin(0.f, dy);
	}
}

// the walk moves on: x unless it stayed vertical, y unless it stayed horizontal, then the teleport
Vec2 advance(Vec2 cur, bool wasVertical, float dx, float dy, Vec2 delta)
{
	float x, y;
	if (wasVertical && wasVertical == s_vertical)
	{
		x = cur.x;
		y = cur.y + dy;
	}
	else
	{
		x = cur.x + dx;
		y = (!wasVertical && wasVertical == s_vertical) ? cur.y : cur.y + dy;
	}
	return Vec2(x + delta.x, y + delta.y);
}

// GameObject::determineSlopeDirection (0x299320) on the object's bytes: +0x444 (left as it was for other rotations),
// +0x440 uphill
void determineSlopeDirection(EdObj* e)
{
	gdobj::GDObj& o = *e->gd;
	const bool fx = e->isFlipX(), fy = e->isFlipY();
	const float r = (float)((int)e->getRotation() % 360);
	const bool r180 = std::fabs(r) == 180.f;
	const bool r90 = r == 90.f || r == -270.f;
	const bool r270 = r == -90.f || r == 270.f;
	const bool r0 = r == 0.f;
	int d = -1;
	if (!fx && !fy) d = r0 ? 0 : r180 ? 3 : r90 ? 4 : r270 ? 5 : -1;
	else if (!fx && fy) d = r0 ? 1 : r180 ? 2 : r270 ? 6 : r90 ? 7 : -1;
	else if (fx && !fy) d = r180 ? 1 : r0 ? 2 : r90 ? 6 : r270 ? 7 : -1;
	else d = r180 ? 0 : r0 ? 3 : r270 ? 4 : r90 ? 5 : -1;
	o.f<bool>(0x440) = d == 0 || d == 3 || d == 6 || d == 7;
	if (d >= 0) o.f<int>(0x444) = d;
}

// GameObject::getObjectDirection (0x299560)
int getObjectDirection(EdObj* e)
{
	determineSlopeDirection(e);
	switch (e->gd->f<int>(0x444))
	{
	case 2: case 3: return 3;
	case 4: case 7: return 2;
	case 5: case 6: return 1;
	default: return 4;
	}
}

// LevelTools::sortChannelOrderObjects' qsort comparators (0x45fd60 / 0x45fe00 / 0x45fea0 / 0x45ff40): the order (+0x6fc),
// then (int)(order +- x or y of +0x708), then the unique id (+0x39c)
int compareChannelOrder(EdObj* a, EdObj* b, int direction)
{
	const gdobj::GDObj& A = *a->gd;
	const gdobj::GDObj& B = *b->gd;
	int ka = A.f<int>(0x6fc), kb = B.f<int>(0x6fc);
	if (ka == kb)
	{
		auto key = [direction](int order, Vec2 p) {
			switch (direction)
			{
			case 1: return (int)((float)order + p.y);
			case 2: return (int)((float)order - p.y);
			case 3: return (int)((float)order - p.x);
			default: return (int)((float)order + p.x);
			}
		};
		ka = key(ka, speedPos(A));
		kb = key(kb, speedPos(B));
		if (ka == kb)
		{
			ka = (int)((unsigned)ka + (unsigned)A.f<int>(0x39c));
			kb = (int)((unsigned)kb + (unsigned)B.f<int>(0x39c));
		}
	}
	return (int)((unsigned)ka - (unsigned)kb);
}

// LevelTools::sortChannelOrderObjects (0x468200) with no dictionary given and moveObjects: the objects by channel (+0x700),
// each channel ordered along the direction of the first rotate trigger (2900, +0x754) that switches to it, then laid out
// from channel 0 following those switches (moveTriggerObjectsToArray 0x468130), the rest by channel in first-seen order
void sortChannelOrderObjects(std::vector<EdObj*>& objects)
{
	std::map<int, int> directions;
	for (EdObj* e : objects)
	{
		const gdobj::GDObj& o = *e->gd;
		if (o.id() == 2900 && o.f<bool>(0x754))
		{
			const int ch = o.f<int>(0x758);
			if (!directions.count(ch)) directions[ch] = getObjectDirection(e);
		}
	}
	std::vector<int> keys;   // (CCDictionary::allKeys: insertion order)
	std::map<int, std::vector<EdObj*>> channels;
	for (EdObj* e : objects)
	{
		const int ch = e->gd->f<int>(0x700);
		auto it = channels.find(ch);
		if (it == channels.end())
		{
			keys.push_back(ch);
			it = channels.emplace(ch, std::vector<EdObj*>()).first;
		}
		it->second.push_back(e);
	}
	for (int ch : keys)
	{
		auto d = directions.find(ch);
		const int direction = d == directions.end() ? 4 : d->second;
		auto& list = channels[ch];
		std::sort(list.begin(), list.end(), [direction](EdObj* a, EdObj* b) { return compareChannelOrder(a, b, direction) < 0; });
	}
	objects.clear();
	// moveTriggerObjectsToArray(objects, dict, 0)
	auto cur = channels.find(0);
	while (cur != channels.end() && !cur->second.empty())
	{
		auto& list = cur->second;
		EdObj* e = list.front();
		objects.push_back(e);
		list.erase(list.begin());
		const gdobj::GDObj& o = *e->gd;
		if (o.id() == 2900 && o.f<bool>(0x754))
		{
			cur = channels.find(o.f<int>(0x758));
			if (cur == channels.end()) break;
		}
	}
	for (int ch : keys)
	{
		auto& list = channels[ch];
		objects.insert(objects.end(), list.begin(), list.end());
	}
}
}

namespace gdtiming
{
float timeWarp() { return s_timeWarp; }
bool vertical() { return s_vertical; }
int objectDirection(EdObj* e) { return getObjectDirection(e); }
void sortChannelOrderObjects(std::vector<EdObj*>& objects) { ::sortChannelOrderObjects(objects); }

// LevelTools::posForTimeInternal (0x4676d0): the position the level's speed objects put time `t` at
Vec2 posForTimeInternal(float t, const std::vector<EdObj*>& objects, int speed, bool platformer, bool ignoreMinorAxis,
						bool ignoreWarp, int& rotateChannel)
{
	float value = platformer ? 311.58011f : speedValue(speed);
	if (objects.empty() || platformer) return Vec2(value * t, 0.f);
	float acc = 0.f, warp = 1.f;
	s_timeWarp = 1.f;
	Vec2 cur(0.f, 0.f);
	s_reversed = false;
	s_vertical = false;
	rotateChannel = 0;
	for (EdObj* e : objects)
	{
		gdobj::GDObj& o = *e->gd;
		const float seg = warp * value;
		const Vec2 p = speedPos(o);
		float dx = (p.x >= 0.f ? p.x : 0.f) - cur.x;
		float dy = (p.y >= 0.f ? p.y : 0.f) - cur.y;
		const bool wasVertical = s_vertical;
		clampStep(dx, dy);
		if (o.f<int>(0x700) != rotateChannel)
		{
			dy = 0.f;
			dx = 0.f;
		}
		const float next = std::fabs(s_vertical ? dy : dx) / seg + acc;
		if (next >= t)
		{
			float d = (t - acc) * seg;
			if (s_vertical != s_reversed) d = d * -1.f;
			if (s_vertical) cur.y = cur.y + d;
			else cur.x = cur.x + d;
			if (ignoreMinorAxis)
			{
				if (s_vertical) cur.x = 0.f;
				else cur.y = 0.f;
			}
			return cur;
		}
		Vec2 delta(0.f, 0.f);
		switch (const short type = speedType(o))
		{
		case -5: delta = teleportDelta(o); break;
		case -4:
			applyRotate(o);
			if (o.f<bool>(0x754))
			{
				rotateChannel = o.f<int>(0x758);
				o.f<bool>(0x73a) = true;
			}
			break;
		case -3: break;
		case -2:
			s_timeWarp = o.f<float>(0x6f4);
			if (!ignoreWarp) warp = s_timeWarp;
			break;
		case -1: s_reversed = !s_reversed; break;
		default: value = speedValue(type); break;
		}
		acc = next;
		cur = advance(cur, wasVertical, dx, dy, delta);
	}
	float d = ((t - acc) * value) * warp;
	if (s_vertical != s_reversed) d = d * -1.f;
	if (s_vertical) cur.y = cur.y + d;
	else cur.x = cur.x + d;
	if (ignoreMinorAxis)
	{
		if (s_vertical) cur.x = 0.f;
		else cur.y = 0.f;
	}
	return cur;
}

// LevelTools::timeForPos (0x466cc0): the time at `pos`, the walk stopping in the step that holds it once the channel /
// order (a start position's) or the object `id` is reached
float timeForPos(Vec2 pos, const std::vector<EdObj*>& objects, int speed, int order, int channel, bool songTriggers,
				 bool platformer, bool ignoreWarp, bool ignoreRotate, int id)
{
	if (pos.x <= 0.f) return 0.f;
	float value = platformer ? 311.58011f : speedValue(speed);
	s_reversed = false;
	s_vertical = false;
	float warp = 1.f;
	s_timeWarp = 1.f;
	if (objects.empty() || platformer) return pos.x / value;
	float acc = 0.f;
	Vec2 cur(0.f, 0.f);
	std::map<int, int> maxOrder;   // per channel
	int ch = 0;
	bool found = false;
	for (EdObj* e : objects)
	{
		const gdobj::GDObj& o = *e->gd;
		const float seg = warp * value;
		if (!songTriggers && speedType(o) == -3) continue;
		const int before = maxOrder[ch];
		if (o.f<int>(0x6fc) > maxOrder[ch]) maxOrder[ch] = o.f<int>(0x6fc);
		if (id > 0 && o.f<int>(0x39c) == id) found = true;
		const Vec2 p = speedPos(o);
		float dx = (p.x >= 0.f ? p.x : 0.f) - cur.x;
		float dy = (p.y >= 0.f ? p.y : 0.f) - cur.y;
		const bool wasVertical = s_vertical;
		clampStep(dx, dy);
		const float step = std::fabs(s_vertical ? dy : dx) / seg;
		bool check = found;
		if (!check && (channel == ch || channel == -1))
			check = order <= 0 || maxOrder[ch] >= order || before == order;
		if (check)
		{
			bool hit = false;
			if (!s_vertical)
				hit = (pos.x >= cur.x && p.x >= pos.x) || (cur.x >= pos.x && pos.x >= p.x);
			if (!hit && !ignoreRotate && s_vertical)
				hit = (pos.y >= cur.y && p.y >= pos.y) || (cur.y >= pos.y && pos.y >= p.y);
			if (hit) return std::fabs(s_vertical ? cur.y - pos.y : cur.x - pos.x) / seg + acc;
		}
		Vec2 delta(0.f, 0.f);
		switch (const short type = speedType(o))
		{
		case -5: delta = teleportDelta(o); break;
		case -4:
			applyRotate(o);
			if (o.f<bool>(0x754)) ch = o.f<int>(0x758);
			break;
		case -3: break;
		case -2:
			s_timeWarp = o.f<float>(0x6f4);
			if (!ignoreWarp) warp = s_timeWarp;
			break;
		case -1: s_reversed = !s_reversed; break;
		default: value = speedValue(type); break;
		}
		acc = acc + step;
		cur = advance(cur, wasVertical, dx, dy, delta);
	}
	return std::fabs(s_vertical ? cur.y - pos.y : cur.x - pos.x) / (warp * value) + acc;
}
}

// --- LevelEditorLayer -------------------------------------------------------------------------------------------------

// LevelTools::sortSpeedObjects (0x468480) on DrawGridLayer's speed objects: +0x708 = getStartPos (+0x3c8), a teleport's
// target (+0x77c) one of its target group's (+0x5c8) objects (CCArray::randomObject), the portals moved to their rect's
// leading edge -/+ 15 unless +0x5d2, all sorted by channel order before and after
void LevelEditorLayer::sortSpeedObjects()
{
	auto& objects = _gridSpeedObjects;
	if (objects.empty()) return;
	for (EdObj* e : objects)
	{
		gdobj::GDObj& o = *e->gd;
		o.f<Vec2>(0x708) = o.f<Vec2>(0x3c8);
		if (speedType(o) != -5) continue;
		const int group = o.f<int>(0x5c8);
		std::vector<EdObj*> members;   // GJBaseGameLayer::getGroup
		if (group > 0)
			for (EdObj* m : _objects)
				if (m->live && std::find(m->gd->groups.begin(), m->gd->groups.end(), (short)group) != m->gd->groups.end())
					members.push_back(m);
		EdObj* target = nullptr;
		if (!members.empty())
		{
			float r = (float)GameToolbox::crand() / 32767.f;
			if (r == 1.f) r = 0.f;
			target = members[(size_t)(int)((float)members.size() * r)];
		}
		o.f<Vec2>(0x77c) = (target ? target : e)->gd->f<Vec2>(0x3c8);
	}
	sortChannelOrderObjects(objects);
	bool reversed = false, vertical = false;
	for (EdObj* e : objects)
	{
		gdobj::GDObj& o = *e->gd;
		bool snap;
		switch (o.id())
		{
		case 36: case 84: case 141: case 1022: case 1330: case 1333: case 1594: case 1704: case 1751: case 3027:
			snap = false;
			break;
		case 200: case 201: case 202: case 203: case 1334: case 2902:
			snap = true;
			break;
		default:
			snap = o.f<bool>(0x5d0);
			break;
		}
		if (snap && !o.f<bool>(0x5d2))
		{
			GameObject* n = e->main();
			const Rect r = n ? n->gdObjectRect() : Rect(e->getPosition(), Size(0.f, 0.f));   // GameObject::getObjectRect
			Vec2 c(r.size.width * 0.5f + r.origin.x, r.size.height * 0.5f + r.origin.y);
			if (vertical)
			{
				const float h = r.size.height * 0.5f;
				if (reversed) c.y = (c.y - h) - 15.f;
				else c.y = (h + c.y) + 15.f;
			}
			else
			{
				const float w = r.size.width * 0.5f;
				if (reversed) c.x = (w + c.x) + 15.f;
				else c.x = (c.x - w) - 15.f;
			}
			o.f<Vec2>(0x708) = c;
		}
		const short type = speedType(o);
		if (type == -4)
		{
			if (!o.f<bool>(0x755))
			{
				const int move = o.f<int>(0x740);
				vertical = move == 3 || move == 4;
				const int ground = o.f<int>(0x744);
				reversed = ground == 1 || ground == 3;
			}
		}
		else if (type == -1)
			reversed = !reversed;
	}
	sortChannelOrderObjects(objects);
}

// LevelEditorLayer::timeForPos (0x3fd120) and the other editor callers: LevelTools::timeForPos with the level's start speed
// (+0x14c) and platformer flag (+0x155)
float LevelEditorLayer::editorTimeForPos(Vec2 pos, int order, int channel, bool songTriggers, bool ignoreWarp, bool ignoreRotate, int id)
{
	return gdtiming::timeForPos(pos, _gridSpeedObjects, _gdSettings->f<int>(0x14c), order, channel, songTriggers,
								_gdSettings->f<bool>(0x155), ignoreWarp, ignoreRotate, id);
}

// LevelEditorLayer::posForTime (0x3fd1d0) and the grid's calls: posForTimeInternal, the rotate channel at +0x340
Vec2 LevelEditorLayer::editorPosForTime(float t, bool ignoreMinorAxis, bool ignoreWarp)
{
	return gdtiming::posForTimeInternal(t, _gridSpeedObjects, _gdSettings->f<int>(0x14c), _gdSettings->f<bool>(0x155),
										ignoreMinorAxis, ignoreWarp, _rotateChannel);
}

// EditorPauseLayer::init 0x180e80 / updateLevelInfo 0x3ff620: timeForPos(last object x + 340), at least k95 (240ths);
// length: < 10 s tiny, < 30 short, < 60 medium, < 120 long, else XL, platformer 5
float LevelEditorLayer::levelTime(int* lengthKey)
{
	const auto& S = *_gdSettings;
	float t = editorTimeForPos(Vec2(getLastObjectX() + 340.f, 0.f), 0, 0, false, false, false, 0);
	const int k95 = getLevel()->coderInt("k95");
	if (k95 > 0 && t <= (float)k95 / 240.f) t = (float)k95 / 240.f;
	if (lengthKey)
	{
		int len = 0;
		if (S.f<bool>(0x155)) len = 5;
		else
		{
			const int s = (int)t;
			if (s > 9) len = s < 30 ? 1 : s < 60 ? 2 : (s > 0x77) + 3;
		}
		*lengthKey = len;
	}
	return t;
}

// DrawGridLayer::update (0x40a690) while the music plays (EditorUI +0x2cc): the playback time (+0x1f4) runs on by
// dt x the time warp at it (posForTimeInternal's global); only a jump of the music time (+0x1f0) by 1000 or more
// takes the music's position
void LevelEditorLayer::updatePlaybackClock(float dt)
{
	_gridOldPlaybackTime = _gridPlaybackTime;
	if (!_editorUI || !_editorUI->_musicPlaying) return;
	const bool playing = editorMusicPlaying();
	if (_gridMusicTime == -1.f) _gridMusicTime = _editorUI->_musicStart;
	editorPosForTime(_gridPlaybackTime, false, true);
	const float step = dt * gdtiming::timeWarp();
	const float t = playing ? (float)editorMusicTimeMS() / 1000.f : step + _gridMusicTime;
	if (_gridMusicTime == -1.f || std::fabs(t - _gridMusicTime) >= 1000.f) _gridPlaybackTime = t;
	else _gridPlaybackTime = step + _gridPlaybackTime;
	_gridMusicTime = t;
}

// DrawGridLayer::draw (0x40a8a0), the music line's position: playing, posForTimeInternal(+0x1f4) gives +0x1fc (x) or
// +0x200 (y); not playing, the music time (+0x1f0) back to -1; in a playtest both cleared
void LevelEditorLayer::updatePlaybackLine()
{
	if (_playbackMode != 0)
	{
		_playbackX = 0.f;
		_playbackY = 0.f;
		return;
	}
	if (_editorUI && _editorUI->_musicPlaying)
	{
		const Vec2 p = editorPosForTime(_gridPlaybackTime, true, true);
		if (p.x > 0.f)
		{
			_playbackX = p.x;
			_playbackY = 0.f;
		}
		else if (p.y > 0.f)
		{
			_playbackX = 0.f;
			_playbackY = p.y;
		}
	}
	else
		_gridMusicTime = -1.f;
}

// --- EditorUI ---------------------------------------------------------------------------------------------------------

// EditorUI::updatePlaybackBtn (0x1b4630): stop frame while the music plays and no playtest runs; disabled, grey
// (word_140703290 166, 166, 166) and 175 opaque during a playtest
void EditorUI::updatePlaybackBtn()
{
	const bool idle = _editorLayer->playbackMode() == 0;
	if (auto* s = dynamic_cast<Sprite*>(_playbackBtn->getSprite()))
		s->setSpriteFrame(SpriteFrameCache::getInstance()->getSpriteFrameByName(_musicOn && idle ? "GJ_stopMusicBtn_001.png" : "GJ_playMusicBtn_001.png"));
	_playbackBtn->setEnabled(idle);
	if (Node* s = _playbackBtn->getSprite())
	{
		s->setColor(idle ? Color32(255, 255, 255, 255) : Color32(166, 166, 166, 255));
		s->setOpacity(idle ? 255 : 175);
	}
	_musicPlaying = _musicOn && idle;
}

// EditorUI::onPlayback (0x1b4170)
void EditorUI::onPlayback()
{
	if (_paused) return;
	LevelEditorLayer& L = *_editorLayer;
	if (L.playbackMode() != 0) return;
	L._resumeTimer = 2;
	L._mainSongStopped = false;
	bool resume = false;
	if (!_musicOn)
	{
		resume = true;
		L.pauseAudio();
	}
	L._playbackOrder = 0;
	L.clearAudioTriggerQueues();
	L._processAudioTriggers = true;
	if (_musicOn)
	{
		L.stopPlaybackAudio();
		L._sortTriggersDirty = true;
	}
	else
	{
		// (DrawGridLayer +0x278 / +0x279 written as one word: the time markers on, the speed objects flag off)
		L._updateTimeMarkers = true;
		L._updateSpeedObjects = false;
		L.sortSpeedObjects();
		L.loadTimeMarkers();
		Vec2 p = L.toGameLayer(Vec2(0.f, 0.f));
		if (p.x - -30.f < 50.f) p.x = 0.f;
		int order = 0, channel = 0;
		if (EdObj* s = L._playbackObject)
		{
			const gdobj::GDObj& o = *s->gd;
			if (o.id() == 31)
			{
				p = Vec2((float)o.f<double>(0x3b8), (float)o.f<double>(0x3c0));   // getRealPosition
				if (o.startSettings)
				{
					order = o.startSettings->f<int>(0x174);
					channel = o.startSettings->f<int>(0x178);
				}
			}
			else
			{
				p = speedPos(o);
				order = o.f<int>(0x6fc);
				channel = o.f<int>(0x700);
			}
			L._playbackOrder = order;
		}
		_musicStart = L.editorTimeForPos(p, order, channel, false, true, false, 0);
		_musicStartAudio = L.editorTimeForPos(p, order, channel, false, false, false, 0);
		L._gridMusicTime = _musicStart;
		L._gridPlaybackTime = _musicStart;
		L._gridOldPlaybackTime = _musicStart;
	}
	_musicOn = !_musicOn;
	updatePlaybackBtn();
	if (_musicOn)
	{
		// (FMODAudioEngine::updateReverb(0, false) first: no reverb is modelled)
		L.updateGameObjects();
		L.processQueuedAudioTriggers();
	}
	if (resume) L._resumeAudioPending = true;
}
