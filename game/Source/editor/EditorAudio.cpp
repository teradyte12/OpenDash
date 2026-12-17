// The editor's trigger walk (LevelEditorLayer::updateGameObjects) and the music button's audio: the Song / SFX
// triggers before the line replayed into the state they would have reached (GJBaseGameLayer's activated audio).
#include "LevelEditorLayer.h"
#include "EffectGameObject.h"
#include "GJGameLevel.h"
#include "GameManager.h"
#include "GameToolbox/audio.h"
#include "MsvcQsort.h"
#include "MusicDownloadManager.h"
#include "editor/EditorUI.h"
#include "editor/GDObjectCode.h"
#include "axmol/audio/AudioEngine.h"
#include <algorithm>
#include <cmath>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>

using namespace ax;
using gdobj::GDObj;

float gdPitchForIdx(int i);   // FMODAudioEngine::pitchForIdx (PlayLayer.cpp)

namespace
{
int s_sfxInstance = 0;   // dword_14090BFF8

EffectGameObject* liveNode(EdObj* e) { return e ? dynamic_cast<EffectGameObject*>(e->main()) : nullptr; }

using SFXState = LevelEditorLayer::SFXTriggerState;
using SFXFade = LevelEditorLayer::SFXFade;

// GJBaseGameLayer::processSFXState (0x34f1b0): plays the state on from its position time to `t` through its speed fades,
// then takes the Edit state `edit` (type 0 its own speed / volume, 1 its group's speed)
void processSFXState(SFXState& s, const SFXState* edit, int type, float levelTime)
{
	if (s.processed) return;
	float t = levelTime;
	bool advance = true;
	const GDObj* e = edit ? edit->obj->gd.get() : nullptr;
	if (e)
	{
		if (e->f<bool>(0x7bc))   // stop
		{
			s.processed = true;
			return;
		}
		t = (float)edit->startTime;
		advance = e->f<bool>(0x7be) || e->f<bool>(0x78b);
	}
	if (advance)
	{
		if (t > s.positionTime)
		{
			double reached;
			do
			{
				const bool speedOn = s.speedFade.active, groupOn = s.groupSpeedFade.active;
				float to = t;
				float speed = s.speed, group = s.groupSpeed;
				if (speedOn) to = std::fmin((float)(s.speedFade.duration + s.speedFade.start), t);
				if (groupOn) to = std::fmin((float)(s.groupSpeedFade.duration + s.groupSpeedFade.start), to);
				reached = to;
				if (speedOn)
				{
					SFXFade& f = s.speedFade;
					float v = f.target;
					if (f.duration + f.start <= reached) f.active = false;
					else v = (float)((float)(reached - f.start) / f.duration * (double)(float)(v - speed) + (double)speed);
					s.speed = v;
					speed = (speed + v) * 0.5f;
				}
				if (groupOn)
				{
					SFXFade& f = s.groupSpeedFade;
					const float from = group;
					float v = f.target;
					if (f.duration + f.start <= reached) f.active = false;
					else v = (float)((float)(reached - f.start) / f.duration * (double)(float)(v - from) + (double)from);
					s.groupSpeed = v;
					group = (from + v) * 0.5f;
				}
				const double step = reached - s.positionTime;
				if (step <= 0.0 && t > reached) break;   // (no progress: GD would spin here)
				s.positionTime = reached;
				s.playPosition = (double)(float)((float)((float)((float)step * speed) * group) * 1000.f) + s.playPosition;
			} while (t > reached);
		}
		SFXFade& c = type ? s.groupSpeedFade : s.speedFade;
		if (e && e->f<bool>(0x7be))
			c = {(double)t, (double)e->f<float>(0x5bc), edit->speed, 0.f, true};
		else if (c.active)
		{
			if ((double)t <= c.duration + c.start)
			{
				const double old = c.start;
				c.start = t;
				c.duration = c.duration - (double)(float)((double)t - old);
			}
			else
				c.active = false;
		}
	}
	if (type == 0 && (!e || e->f<bool>(0x7bd)))
	{
		SFXFade& f = s.volumeFade;
		const bool on = f.active;
		if (on)
		{
			float v = f.target;
			const float dur = (float)f.duration;
			if (dur > 0.f)
			{
				const float dt = (float)((double)t - f.start);
				if (dur > dt) v = (v - s.volume) * (dt / dur) + s.volume;
			}
			s.volume = v;
		}
		if (e && e->f<bool>(0x7bd))
			f = {(double)t, (double)e->f<float>(0x5bc), edit->volume, 0.f, true};
		else if (on)
		{
			if ((double)t <= f.duration + f.start)
			{
				const double old = f.start;
				f.start = t;
				f.duration = f.duration - (double)(float)((double)t - old);
			}
			else
				f.active = false;
		}
		s.lastUpdateTime = t;
	}
	if (e && e->f<bool>(0x78b) && s.loop)   // stop loop: the position within the current pass
	{
		s.loop = false;
		s.playPosition = s.playPosition - (double)(float)((float)(int)std::floor(s.playPosition / s.length) * s.length);
	}
	if (s.obj->id() == 3602 && !s.loop && s.playPosition > s.length) s.processed = true;
}

// GJBaseGameLayer::canProcessSFX (0x34d340): the unique id (+0x78d / +0x790, else -uniqueID) against the states already
// taken (an earlier one still sounding blocks this one, or is overridden by +0x78e), and the min interval (+0x7b4)
bool canProcessSFX(SFXState& s, std::unordered_map<int, int>& stateIndices, std::unordered_map<int, float>& times,
				   std::vector<SFXState>& states)
{
	const GDObj& o = *s.obj->gd;
	int unique = 0, key;
	if (o.f<bool>(0x78d))
		unique = key = o.f<int>(0x790) > 0 ? o.f<int>(0x790) : -o.f<int>(0x39c);
	else
		key = -o.f<int>(0x39c);
	bool interval = false;
	if (o.f<float>(0x7b4) > 0.f)
	{
		auto it = times.find(key);
		if (it != times.end() && (double)o.f<float>(0x7b4) > s.startTime - (double)it->second) return false;
		interval = true;
	}
	if (unique != 0)
	{
		auto it = stateIndices.find(key);
		if (it != stateIndices.end())
		{
			SFXState& other = states[(size_t)it->second];
			if (o.f<bool>(0x78e))
				other.processed = true;
			else if (!other.processed)
			{
				processSFXState(other, nullptr, 0, (float)s.startTime);
				if (!other.processed) return false;
			}
		}
	}
	stateIndices[key] = s.index;
	if (interval) times[key] = (float)s.startTime;
	return true;
}

// sub_14034D8F0: a group fade from this Edit state's time to `value` over its duration, starting where the group's last one stood
void groupFade(const SFXState& s, float value, std::unordered_map<int, LevelEditorLayer::SFXFade>& fades)
{
	const GDObj& o = *s.obj->gd;
	const int group = o.f<int>(0x7b8);
	auto it = fades.find(group);
	if (it == fades.end())
	{
		fades.emplace(group, LevelEditorLayer::SFXFade{s.startTime, (double)o.f<float>(0x5bc), value, 1.f, true});
		return;
	}
	auto& f = it->second;
	float cur = f.target;
	if (f.duration + f.start > s.startTime) cur = (float)((s.startTime - f.start) / f.duration * (double)(float)(f.target - f.from) + (double)f.from);
	f.start = s.startTime;
	f.target = value;
	f.duration = o.f<float>(0x5bc);
	f.from = cur;
}

std::string songPath(int id) { return MusicDownloadManager::getInstance()->existingSongPath(id); }
}

// FMODAudioEngine::isMusicPlaying(0) / getMusicTimeMS (0x650d0): channel 0's raw position
bool LevelEditorLayer::editorMusicPlaying() { return _fa.isMusicPlaying(0); }
int LevelEditorLayer::editorMusicTimeMS()
{
	GDAudio::Channel* c = _fa.musicChannel(0);
	if (!c) return 0;
	const double sec = c->audioId != -1 ? (double)AudioEngine::getCurrentTime(c->audioId) + c->fileStart : c->pendingPos;
	return (int)(sec * 1000.0);
}

void LevelEditorLayer::clearAudioTriggerQueues()
{
	_songChannelStates.clear();
	_songTriggerStates.clear();
	_sfxTriggerStates.clear();
}

// EditorUI::onPlayback's stop: the whole music group, its volume / pitch maps, FMODAudioEngine::stopAllEffects (0x62520)
void LevelEditorLayer::stopPlaybackAudio()
{
	_fa.stopAllMusic(true);
	_fa.stopAllEffects();
	GameToolbox::stopAllEffects();
	_songAudioID = -1;
	_musicRunning = false;
}

// LevelEditorLayer::activatedAudioTrigger (0x4006f0): at its trigger time (+0x720) while editing
void LevelEditorLayer::activatedAudioTrigger(EdObj* o)
{
	activatedAudioTrigger(o, _playbackMode == 1 ? (float)_levelTime : o->gd->f<float>(0x720));
}

// GJBaseGameLayer::activatedAudioTrigger (0x34cf80): a Song trigger becomes its channel's state, an SFX / SFX Edit trigger
// a state of its own, a Song Edit trigger joins its channel's list (a stop ends the channel)
void LevelEditorLayer::activatedAudioTrigger(EdObj* e, float t)
{
	if (_inAudioReplay) return;
	GDObj& o = *e->gd;
	switch (o.id())
	{
	case 1934:
	{
		SongChannelState& st = _songChannelStates[o.f<int>(0x80c)];
		if (o.f<bool>(0x80a))
		{
			if (st.trigger2)
			{
				st.trigger1 = st.trigger2;
				st.startTime = t;
			}
			st.trigger2 = nullptr;
		}
		else if (o.f<bool>(0x809))
		{
			st.trigger2 = e;
			st.prepareTime = t;
		}
		else
		{
			st.trigger1 = e;
			st.startTime = t;
		}
		break;
	}
	case 3602:
	case 3603:
	{
		SFXTriggerState s;
		const float p = gdPitchForIdx(o.f<int>(0x76c));
		s.obj = e;
		s.instanceID = ++s_sfxInstance;
		s.startTime = t;
		s.positionTime = t;
		s.lastUpdateTime = t;
		s.speed = p;
		s.volume = o.f<float>(0x774);
		s.length = p * o.f<float>(0x7d0) * 1000.f;
		s.index = (int)_sfxTriggerStates.size();
		s.loop = o.f<bool>(0x78a);
		_sfxTriggerStates.push_back(s);
		break;
	}
	case 3605:
		if (o.f<bool>(0x7bc))
		{
			_songChannelStates[o.f<int>(0x80c)].trigger1 = nullptr;
			if (o.f<int>(0x80c) == 0) _mainSongStopped = true;
		}
		else
			_songTriggerStates[o.f<int>(0x80c)].emplace_back(e, (double)t);
		break;
	}
}

namespace
{
// GJBaseGameLayer::processSongState (0x34f640): a channel's song position at `levelTime` from its start, through the
// Song Edit speed ramps (each one integrated as a trapezoid), and its speed / volume there with what is left of the ramps
bool editorSongState(LevelEditorLayer& L, int ch, float spawnDelay, float levelTime, int songOffset, float volume,
					  float speed, std::vector<std::pair<EdObj*, double>>* states, EdObj* obj, int extraMs)
{
	GDAudio& fa = L._fa;
	int off = songOffset;
	float spd = speed;
	bool tail = true;
	if (states && !states->empty())
	{
		EdObj *lastS = nullptr, *lastV = nullptr;
		for (auto& [e, time] : *states)
		{
			GDObj& o = *e->gd;
			o.f<float>(0x720) = (float)time;
			if (time < (double)spawnDelay) continue;
			if (o.f<bool>(0x7bc))
			{
				fa.stopAndRemoveMusic(ch);
				return false;
			}
			if (o.f<bool>(0x7be))
			{
				if (lastS)
				{
					const GDObj& l = *lastS->gd;
					float dur = l.f<float>(0x5bc);
					const float dt = (float)(time - (double)l.f<float>(0x720));
					const float target = gdPitchForIdx(l.f<int>(0x76c));
					float p = target, rest = dt - dur;
					if (dur > 0.f)
					{
						if (dur > dt)
						{
							p = (dt / dur) * (target - spd) + spd;
							dur = dt;
							rest = 0.f;
						}
						off = (int)((float)((float)((p + spd) * 0.5f) * dur) * 1000.f + (float)off);
					}
					if (rest > 0.f) off = (int)((rest * p) * 1000.f + (float)off);
					spd = p;
				}
				else
					off = (int)((float)((float)(time - spawnDelay) * spd) * 1000.f + (float)off);
				lastS = e;
			}
			if (o.f<bool>(0x7bd))
			{
				if (lastV)
				{
					const GDObj& l = *lastV->gd;
					const float dur = l.f<float>(0x5bc), dt = o.f<float>(0x720) - l.f<float>(0x720);
					float v = l.f<float>(0x774);
					if (dur > 0.f && dur > dt) v = (dt / dur) * (v - volume) + volume;
					volume = v;
				}
				lastV = e;
			}
		}
		if (lastS)
		{
			const GDObj& l = *lastS->gd;
			float dur = l.f<float>(0x5bc);
			const float dt = levelTime - l.f<float>(0x720);
			const float target = gdPitchForIdx(l.f<int>(0x76c));
			float p = target, rest = dt - dur, left = 0.f;
			if (dur > 0.f)
			{
				if (dur > dt)
				{
					left = dur - dt;
					p = (dt / dur) * (target - spd) + spd;
					dur = dt;
					rest = 0.f;
				}
				off = (int)((float)((float)((p + spd) * 0.5f) * dur) * 1000.f + (float)off);
			}
			if (rest > 0.f) off = (int)((rest * p) * 1000.f + (float)off);
			fa.st.tweens[2].erase({ch, 1});
			fa.setChannelPitch(ch, 2, p);
			if (left > 0.f)
			{
				GDAudio::Tween tw;
				tw.duration = left;
				tw.from = fa.st.pitch[2][ch];
				tw.to = target;
				tw.value = tw.from;
				fa.st.tweens[2].emplace(std::make_pair(ch, 1), tw);
			}
			tail = false;
		}
		if (lastV)
		{
			const GDObj& l = *lastV->gd;
			const float dur = l.f<float>(0x5bc), dt = levelTime - l.f<float>(0x720), to = l.f<float>(0x774);
			float v = to, left = 0.f;
			if (dur > 0.f && dur > dt)
			{
				left = dur - dt;
				v = (dt / dur) * (to - volume) + volume;
			}
			fa.st.tweens[2].erase({ch, 0});
			fa.setChannelVolume(ch, 2, v);
			if (left > 0.f)
			{
				GDAudio::Tween tw;
				tw.duration = left;
				tw.from = fa.st.vol[2][ch];
				tw.to = to;
				tw.value = tw.from;
				fa.st.tweens[2].emplace(std::make_pair(ch, 0), tw);
			}
		}
	}
	if (tail) off = (int)((float)((levelTime - spawnDelay) * spd) * 1000.f + (float)off);
	if (obj)
	{
		const GDObj& o = *obj->gd;
		if (o.f<bool>(0x78a) && o.f<int>(0x780) > 0)
			if (GDAudio::Channel* c = fa.musicChannel(ch); c && c->loopPoints && c->loopEnd > c->loopStart)
				off = c->loopStart + (int)((unsigned)(off - c->loopStart) % (unsigned)(c->loopEnd - c->loopStart));
		if (o.f<bool>(0x78c)) return true;
	}
	else if (L._gdSettings->f<bool>(0x15e))
		return true;
	fa.setMusicTimeMS(off, ch, extraMs);
	return true;
}
}

// GJBaseGameLayer::processActivatedAudioTriggers (0x34da60): every channel's song from its last Song trigger at the place
// and speed / volume it reached by `levelTime` (the level's own song when channel 0 has none and was not stopped), then
// the SFX still sounding, restarted mid-sound, and the SFX Edits still fading. Nothing is heard until resumeAudio.
void LevelEditorLayer::processActivatedAudioTriggers(float levelTime)
{
	_inAudioReplay = true;
	_processingAudioTriggers = true;
	std::set<int> keep;
	bool channel0 = false;
	for (auto& [ch, st] : _songChannelStates)
	{
		if (EffectGameObject* prep = liveNode(st.trigger2)) activateSongTrigger(prep);
		if (EdObj* e = st.trigger1)
		{
			GDObj& o = *e->gd;
			o.f<float>(0x720) = (float)st.startTime;
			const float spd = gdPitchForIdx(o.f<int>(0x76c)), vol = o.f<float>(0x774);
			_fa.loadMusic(songPath(o.f<int>(0x760)), spd, vol, o.f<bool>(0x78a), ch, o.f<bool>(0x78c));
			if (o.f<bool>(0x78a) && (o.f<int>(0x778) > 0 || o.f<int>(0x780) > 0))
			{
				_fa.st.tweens[2].erase({ch, 0});
				_fa.st.tweens[2].erase({ch, 1});
				_fa.setMusicLoop(ch, true);
				int end = o.f<int>(0x780);
				if (GDAudio::Channel* c = _fa.musicChannel(ch))
				{
					if (o.f<int>(0x778) > 0 && end <= 0) end = c->loopPoints ? c->loopEnd : (int)GDAudio::soundLengthMs(c->path);
					if (o.f<int>(0x778) > 0 || end > 0) _fa.startMusic(o.f<int>(0x778), end, 0, 0, true, ch, true);
				}
			}
			if (editorSongState(*this, ch, o.f<float>(0x720), levelTime, o.f<int>(0x778), vol, spd,
								 _songTriggerStates.count(ch) ? &_songTriggerStates[ch] : nullptr, e, 0))
				keep.insert(ch);
		}
		if (ch == 0 && (st.trigger1 || st.startTime > 0.0)) channel0 = true;
	}
	if (!channel0 && !_mainSongStopped)
	{
		const std::string path = getLevel()->getAudioPath();
		_fa.loadMusic(path, 1.f, 1.f, m_platformerMode, 0, _gdSettings->f<bool>(0x15e));
		if (editorSongState(*this, 0, 0.f, levelTime, (int)(float)(_gdSettings->f<float>(0x158) * 1000.0), 1.f, 1.f,
							 _songTriggerStates.count(0) ? &_songTriggerStates[0] : nullptr, nullptr, 0))
			keep.insert(0);
	}
	_fa.stopMusicNotInSet(keep);   // FMODAudioEngine::stopMusicNotInSet (0x651c0)

	// ---- the SFX
	std::unordered_map<int, int> stateIndices;            // canProcessSFX: unique key -> state index
	std::unordered_map<int, float> times;                 // canProcessSFX: unique key -> last start
	std::unordered_map<int, std::vector<int>> byUID;      // trigger uniqueID -> instance ids
	std::unordered_map<int, int> instanceIndex;           // instance id -> state index
	std::unordered_map<int, std::vector<int>> byGroup;    // sfx group (+0x7b8) -> instance ids
	std::unordered_map<int, SFXFade> speedFades, volumeFades;
	for (SFXTriggerState& s : _sfxTriggerStates)
	{
		const GDObj& o = *s.obj->gd;
		if (o.id() == 3602)
		{
			if (canProcessSFX(s, stateIndices, times, _sfxTriggerStates))
			{
				byUID[o.f<int>(0x39c)].push_back(s.instanceID);
				instanceIndex[s.instanceID] = s.index;
				if (o.f<int>(0x7b8) > 0) byGroup[o.f<int>(0x7b8)].push_back(s.instanceID);
			}
			else
				s.processed = true;
			continue;
		}
		if (o.id() != 3603) continue;
		std::vector<int> targets;   // (an unordered_set in GD: each instance once)
		auto add = [&](const std::vector<int>& ids) {
			for (int id : ids)
				if (std::find(targets.begin(), targets.end(), id) == targets.end()) targets.push_back(id);
		};
		if (int g = o.f<int>(0x7c0); g > 0)   // the SFX triggers in group +0x7c0
		{
			g = std::min(g, 9999);
			for (EdObj* x : _objects)
				if (x->id() == 3602 && std::find(x->gd->groups.begin(), x->gd->groups.end(), (short)g) != x->gd->groups.end())
					if (auto it = byUID.find(x->uniqueID()); it != byUID.end()) add(it->second);
		}
		if (const int u = o.f<int>(0x790); u > 0)   // the one with unique id +0x790
			if (auto it = stateIndices.find(u); it != stateIndices.end())
				if (auto b = byUID.find(_sfxTriggerStates[(size_t)it->second].obj->uniqueID()); b != byUID.end()) add(b->second);
		for (int id : targets)
			if (auto it = instanceIndex.find(id); it != instanceIndex.end())
				processSFXState(_sfxTriggerStates[(size_t)it->second], &s, 0, levelTime);
		if (const int g = o.f<int>(0x7b8); g > 0)   // its sfx group
		{
			targets.clear();
			if (auto b = byGroup.find(g); b != byGroup.end()) add(b->second);
			for (int id : targets)
				if (auto it = instanceIndex.find(id); it != instanceIndex.end())
					processSFXState(_sfxTriggerStates[(size_t)it->second], &s, 1, levelTime);
			if (o.f<bool>(0x7be)) groupFade(s, s.speed, speedFades);
			if (o.f<bool>(0x7bd)) groupFade(s, s.volume, volumeFades);
		}
	}
	// FMODAudioEngine::updateChannel(group, 1, pitch / volume, 0): the group values reached, at once
	for (int n = 0; n < 2; ++n)
		for (auto& [g, f] : n == 0 ? speedFades : volumeFades)
		{
			float v = f.target;
			if (f.start + f.duration > (double)levelTime)
				v = (float)((double)(float)(levelTime - f.start) / f.duration * (double)(float)(f.target - f.from) + (double)f.from);
			_fa.updateChannel(g, 1, n == 0 ? 1 : 0, 0.f, v);
		}
	for (SFXTriggerState& s : _sfxTriggerStates)
	{
		processSFXState(s, nullptr, 0, levelTime);
		GDObj& o = *s.obj->gd;
		EffectGameObject* t = liveNode(s.obj);
		if (o.id() == 3602)
		{
			if (s.processed || !t) continue;
			// activateSFXTrigger with the end moved back by the time played (a fade out ends where it would have), then the
			// channel's pitch / volume = the state's and its position = where the sound is
			_fa.st.elapsed = (float)s.startTime;
			const bool hadEnd = t->_props.count(410) != 0;
			const std::string savedEnd = hadEnd ? t->_props[410] : std::string();
			const bool moveEnd = !o.f<bool>(0x78a) && o.f<int>(0x784) != 0;
			if (moveEnd)
			{
				int end = o.f<int>(0x780);
				if (end <= 0) end = (int)(o.f<float>(0x7d0) * 1000.0 * (o.f<int>(0x76c) ? gdPitchForIdx(o.f<int>(0x76c)) : 1.0));
				t->setProp(410, std::to_string((int)((double)end - s.playPosition)));
			}
			const int ch = activateSFXTrigger(t);
			if (hadEnd) t->setProp(410, savedEnd);
			else if (moveEnd) t->setProp(410, "0");
			if (ch <= 0) continue;
			_fa.st.tweens[0].erase({ch, 1});
			_fa.setChannelPitch(ch, 0, s.speed);
			_fa.st.tweens[0].erase({ch, 0});
			_fa.setChannelVolume(ch, 0, s.volume);
			if (auto it = _fa.channels.find(ch); it != _fa.channels.end())
			{
				GDAudio::Channel& c = it->second;
				if (o.f<bool>(0x78a) && !s.loop)
				{
					c.loop = false;
					if (c.audioId != -1) AudioEngine::setLoop(c.audioId, false);
				}
				const double ms = (double)o.f<int>(0x778) + s.playPosition -
								  (double)(int)((float)(int)std::floor(s.playPosition / s.length) * s.length);
				if (c.audioId != -1)
				{
					AudioEngine::stop(c.audioId);
					c.audioId = -1;
				}
				c.pendingPos = (double)(unsigned)(int)ms / 1000.0;
			}
		}
		else if (o.id() == 3603 && t)
		{
			// what is left of its fade, from now; past its end only its proximity volume applies (+0x7d4)
			const float left = (o.f<float>(0x5bc) + o.f<float>(0x720)) - levelTime;
			const bool disabled = left < 0.f;
			const bool had = t->_props.count(10) != 0;
			const std::string saved = had ? t->_props[10] : std::string();
			t->setProp(10, std::to_string(left));
			if (disabled) _audioApplyDisabled.insert(t);
			if (o.f<int>(0x5c8) > 0 || !disabled) activateSFXEditTrigger(t);
			_audioApplyDisabled.erase(t);
			if (had) t->setProp(10, saved);
			else t->setProp(10, "0");
		}
	}
	_fa.st.elapsed = levelTime;
	_processingAudioTriggers = false;
	_sfxTriggerStates.clear();
	_inAudioReplay = false;
}

// GJBaseGameLayer::processQueuedAudioTriggers (0x345a70)
void LevelEditorLayer::processQueuedAudioTriggers()
{
	_queueAudioTriggers = false;
	std::vector<EdObj*> queue;
	queue.swap(_queuedAudioTriggers);
	for (EdObj* e : queue)
	{
		EffectGameObject* t = liveNode(e);
		switch (e->id())
		{
		case 1934: if (t) activateSongTrigger(t); break;
		case 3602: if (t) activateSFXTrigger(t); break;
		case 3603: if (t) activateSFXEditTrigger(t); break;
		case 3605:
			if (_practiceMusicSync || !_isPracticeMode)
			{
				activatedAudioTrigger(e);
				if (_queueAudioTriggers) _queuedAudioTriggers.push_back(e);
				else if (t) activateSongEditTrigger(t);
			}
			break;
		}
	}
}

// LevelEditorLayer::activateTriggerEffect (0x3fb900), the parts that run without Preview Mode's effect manager: the
// gates, the rotate trigger's channel switch and the audio triggers (live when the line passes them, else collected for
// processActivatedAudioTriggers on the music button's first walk)
bool LevelEditorLayer::activateTriggerEffect(EdObj* e, double cur, double play, double bound, bool active)
{
	(void)cur;
	(void)play;
	(void)bound;
	GDObj& o = *e->gd;
	if (o.f<bool>(0x28e)) return true;
	if (_editorLDM && o.f<bool>(0x4f3)) return true;
	if (o.f<bool>(0x5d0) && !(o.f<bool>(0x5b4) || o.f<bool>(0x5b5))) return true;
	if (o.f<bool>(0x4ee)) return true;   // colour triggers: Preview Mode only
	EffectGameObject* t = liveNode(e);
	switch (o.id())
	{
	case 1934:
		if (!active) break;
		if (t) activateSongTrigger(t);
		return true;
	case 2900:
		if (o.f<bool>(0x754)) _previewChannel = o.f<int>(0x758);
		return true;
	case 3602:
		if (!active) break;
		if (t) activateSFXTrigger(t);
		return true;
	case 3603:
		if (!active) break;
		if (t) activateSFXEditTrigger(t);
		return true;
	case 3605:
		if (!active) break;
		if (_practiceMusicSync || !_isPracticeMode) activatedAudioTrigger(e);
		if (_queueAudioTriggers) _queuedAudioTriggers.push_back(e);
		else if (t) activateSongEditTrigger(t);
		return true;
	default:
		return true;
	}
	if (_previewPlaying && _processAudioTriggers) activatedAudioTrigger(e);
	return true;
}

// LevelEditorLayer::updateGameObjects (0x3fa960), run every editing frame. Ported: the start object, the per-trigger
// reset, the re-sort and trigger times, the walk in 10 s steps up to the music line with its channel switches, and the
// audio. Not ported (Preview Mode's GJEffectManager has no OpenDash counterpart that can be stepped from a start time):
// the colour / pulse / opacity / shader / gradient / middleground / background-speed preview, and the spawn, toggle and
// stop triggers' preview (spawnGroupPreview, addDelayedSpawn, toggleGroupPreview, stopTriggersInGroup). Without the
// music, the walk only drives those, so it runs while the music plays.
void LevelEditorLayer::updateGameObjects()
{
	if (_playbackMode != 0) return;
	_previewPlaying = _editorUI && _editorUI->_musicPlaying;
	for (EdObj* e : _spawnOrderObjects)
	{
		GDObj& o = *e->gd;
		o.f<int>(0x4c0) = 0;
		o.f<bool>(0x28e) = false;
		if (o.f<bool>(0x5d1))
		{
			o.f<bool>(0x5b4) = false;
			o.f<bool>(0x5b5) = false;
			o.f<float>(0x688) = e->getPosition().x;
		}
	}
	if (_sortTriggersDirty || (_editorUI && _editorUI->_movedSpecial) || _updateSpeedObjects)
	{
		_sortTriggersDirty = false;
		if (_editorUI) _editorUI->_movedSpecial = false;
		for (EdObj* e : _spawnOrderObjects) e->gd->f<Vec2>(0x708) = e->gd->f<Vec2>(0x3c8);   // getStartPos
		_updateTimeMarkers = true;
		_updateSpeedObjects = false;
		sortSpeedObjects();
		loadTimeMarkers();
		gdtiming::sortChannelOrderObjects(_spawnOrderObjects);
		std::unordered_map<const EdObj*, int> tags;
		int i = 1;
		for (EdObj* e : _spawnOrderObjects)
		{
			GDObj& o = *e->gd;
			o.f<float>(0x720) = editorTimeForPos(o.f<Vec2>(0x708), o.f<int>(0x6fc), o.f<int>(0x700), false, true, false, 0);
			tags[e] = i++;
		}
		// sub_1403ECE80: by time, a tie by time + tag
		msvcQsort(_spawnOrderObjects, [&tags](EdObj* pa, EdObj* pb) {
			float a = pa->gd->f<float>(0x720), b = pb->gd->f<float>(0x720);
			if (a == b)
			{
				a += (float)tags[pa];
				b += (float)tags[pb];
			}
			return (a > b) - (b > a);
		});
	}
	if (_previewPlaying)
	{
		const double playTime = _gridPlaybackTime;
		_previewChannel = 0;   // resetSpawnChannelIndex
		for (EdObj* e : _spawnOrderObjects)
			if (e->gd->f<bool>(0x5d0)) e->gd->f<bool>(0x5b4) = e->gd->f<bool>(0x6f8);
		size_t index = 0;
		double cur = -9.999999974752427e-07;
		while (cur < playTime)
		{
			double step = 10.0;
			cur += 10.0;
			if (cur > playTime)
			{
				step = 10.0 - (cur - playTime);
				cur = playTime;
			}
			const bool active = _previewPlaying && cur > (double)_gridOldPlaybackTime;
			while (index < _spawnOrderObjects.size())
			{
				EdObj* e = _spawnOrderObjects[index];
				GDObj& o = *e->gd;
				const float delay = o.f<float>(0x720);
				if (cur < (double)delay && !o.f<bool>(0x5d1)) break;
				const bool a = active && delay > _gridOldPlaybackTime;
				++index;
				if (o.f<bool>(0x5d1)) continue;   // spawn-triggered ones run only from their spawn trigger
				if (_playbackOrder < o.f<int>(0x6fc)) _playbackOrder = o.f<int>(0x6fc);
				if (_previewChannel != o.f<int>(0x700)) continue;
				if (!activateTriggerEffect(e, cur, playTime, step, a))
				{
					--index;
					step -= cur - (double)delay;
					cur = delay;
					break;
				}
			}
		}
	}
	if (_processAudioTriggers)
	{
		_processAudioTriggers = false;
		if (!_previewPlaying) return;
		processActivatedAudioTriggers(_editorUI->_musicStartAudio);
		clearAudioTriggerQueues();
	}
}
