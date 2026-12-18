// GJBaseGameLayer's Song / Song Edit / SFX / SFX Edit trigger runtime and PlayLayer's music (2.2091)
#include "PlayLayer.h"
#include "EffectGameObject.h"
#include "GJGameLevel.h"
#include "GameManager.h"
#include "GameToolbox/audio.h"
#include "GameToolbox/rand.h"
#include "MusicDownloadManager.h"
#include "PlayerObject.h"
#include "axmol/audio/AudioEngine.h"
#include "axmol/base/Director.h"
#include <algorithm>
#include <cmath>
#include <set>
#include <unordered_set>

using namespace ax;

float gdPitchForIdx(int i);   // FMODAudioEngine::pitchForIdx 0x5f550

namespace
{
int s_sfxInstance = 0;   // dword_14090BFF8

float clampKey(float v) { return std::clamp(v, -1e9f, 1e9f); }

std::string songPath(int id) { return MusicDownloadManager::getInstance()->existingSongPath(id); }

using SFXState = PlayLayer::AudioSFXState;
using Fade = PlayLayer::AudioFade;

// GJBaseGameLayer::processSFXState 0x34f1b0: the state played on to `t` through its speed fades, then the Edit state
// `edit` taken (type 0 its own speed / volume, 1 its group's speed)
void processSFXState(SFXState& s, const SFXState* edit, const PlayLayer::AudioKeys* ek, int type, float levelTime)
{
	if (s.processed) return;
	float t = levelTime;
	bool advance = true;
	if (edit)
	{
		if (ek->stop)
		{
			s.processed = true;
			return;
		}
		t = (float)edit->startTime;
		advance = ek->changeSpeed || ek->stopLoop;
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
					Fade& f = s.speedFade;
					float v = f.target;
					if (f.duration + f.start <= reached) f.active = false;
					else v = (float)((float)(reached - f.start) / f.duration * (double)(float)(v - speed) + (double)speed);
					s.speed = v;
					speed = (speed + v) * 0.5f;
				}
				if (groupOn)
				{
					Fade& f = s.groupSpeedFade;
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
		Fade& c = type ? s.groupSpeedFade : s.speedFade;
		if (edit && ek->changeSpeed)
			c = {(double)t, (double)ek->duration, edit->speed, 0.f, true};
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
	if (type == 0 && (!edit || ek->changeVolume))
	{
		Fade& f = s.volumeFade;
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
		if (edit && ek->changeVolume)
			f = {(double)t, (double)ek->duration, edit->volume, 0.f, true};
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
	if (edit && ek->stopLoop && s.loop)   // stop loop: the position within the current pass
	{
		s.loop = false;
		s.playPosition = s.playPosition - (double)(float)((float)(int)std::floor(s.playPosition / s.length) * s.length);
	}
	if (s.obj && s.obj->getID() == 3602 && !s.loop && s.playPosition > s.length) s.processed = true;
}

// GJBaseGameLayer::canProcessSFX 0x34d340: the unique id against the states already taken (an earlier one still sounding
// blocks this one, or is overridden), and the min interval
bool canProcessSFX(SFXState& s, const PlayLayer::AudioKeys& k, std::unordered_map<int, int>& stateIndices,
				   std::unordered_map<int, float>& times, std::vector<SFXState>& states)
{
	int unique = 0, key;
	if (k.unique) unique = key = k.sfxUniqueID > 0 ? k.sfxUniqueID : -k.uid;
	else key = -k.uid;
	bool interval = false;
	if (k.minInterval > 0.f)
	{
		auto it = times.find(key);
		if (it != times.end() && (double)k.minInterval > s.startTime - (double)it->second) return false;
		interval = true;
	}
	if (unique != 0)
	{
		auto it = stateIndices.find(key);
		if (it != stateIndices.end())
		{
			SFXState& other = states[(size_t)it->second];
			if (k.override)
				other.processed = true;
			else if (!other.processed)
			{
				processSFXState(other, nullptr, nullptr, 0, (float)s.startTime);
				if (!other.processed) return false;
			}
		}
	}
	stateIndices[key] = s.index;
	if (interval) times[key] = (float)s.startTime;
	return true;
}

// sub_14034D8F0: a group fade from this Edit state's time to `value` over its duration, from where the last one stood
void groupFade(const SFXState& s, const PlayLayer::AudioKeys& k, float value, std::unordered_map<int, Fade>& fades)
{
	auto it = fades.find(k.sfxGroup);
	if (it == fades.end())
	{
		fades.emplace(k.sfxGroup, Fade{s.startTime, (double)k.duration, value, 1.f, true});
		return;
	}
	Fade& f = it->second;
	float cur = f.target;
	if (f.duration + f.start > s.startTime) cur = (float)((s.startTime - f.start) / f.duration * (double)(float)(f.target - f.from) + (double)f.from);
	f.start = s.startTime;
	f.target = value;
	f.duration = k.duration;
	f.from = cur;
}
}

// SFXTriggerGameObject::customObjectSetup: the keys behind its fields (406 / 490 clamped to +-1e9)
PlayLayer::AudioKeys PlayLayer::audioKeys(EffectGameObject* t)
{
	AudioKeys k;
	k.id = t->getID();
	k.uid = t->_uniqueID;
	k.soundID = t->pI(392);
	k.speed = t->pI(404);
	k.pitchIdx = t->pI(405);
	k.volume = clampKey(t->pF(406));
	k.reverb = t->pB(407);
	k.fft = t->pB(412);
	k.loop = t->pB(413);
	k.stopLoop = t->pB(414);
	k.unique = t->pB(415);
	k.sfxUniqueID = t->pI(416);
	k.override = t->pB(420);
	k.start = t->pI(408);
	k.fadeIn = t->pI(409);
	k.end = t->pI(410);
	k.fadeOut = t->pI(411);
	k.stop = t->pB(417);
	k.changeVolume = t->pB(418);
	k.changeSpeed = t->pB(419);
	k.targetGroup = t->pI(51);
	k.centerGroup = t->pI(71);
	k.volNear = t->pF(421);
	k.volMed = t->pF(422);
	k.volFar = t->pF(423);
	k.distNear = t->pI(424);
	k.distMed = t->pI(425);
	k.distFar = t->pI(426);
	k.proxMode = t->pI(458);
	k.p1 = t->pB(138);
	k.p2 = t->pB(200);
	k.camera = t->pB(428);
	k.ignoreVolumeTest = t->pB(489);
	k.duration = t->pF(10);
	k.preload = t->pB(433);
	k.minInterval = t->pF(434);
	k.sfxGroup = t->pI(455);
	k.groupID = t->pI(457);
	k.dontReset = t->pB(595);
	k.speedVar = t->pI(596);
	k.pitchVar = t->pI(597);
	k.volumeVar = t->pF(598);
	k.pitchSteps = t->pB(599);
	k.soundDuration = clampKey(t->pF(490));
	k.prep = t->pB(399);
	k.loadPrep = t->pB(400);
	k.songChannel = t->pI(432);
	k.reverbType = t->pI(502);
	k.reverbEnabled = t->pB(503);
	return k;
}

// GJBaseGameLayer::pauseAudio 0x340330 / resumeAudio 0x340480 / resetAudio 0x340590 (the sounds outside the trigger
// channels: playEffect's and the practice music)
void PlayLayer::pauseAudio()
{
	_fa.pauseAudio();
	for (int id : GameToolbox::effectIds()) AudioEngine::pause(id);
	if (_practiceMusicID != -1) AudioEngine::pause(_practiceMusicID);
	_musicRunning = false;
}

void PlayLayer::resumeAudio()
{
	_fa.resumeAudio();
	for (int id : GameToolbox::effectIds()) AudioEngine::resume(id);
	if (_practiceMusicID != -1) AudioEngine::resume(_practiceMusicID);
	_musicRunning = _fa.isMusicPlaying(0);
}

void PlayLayer::resetAudio()
{
	_fa.clearAllAudio();
	GameToolbox::stopAllEffects();
	_musicRunning = false;
}

void PlayLayer::setupAudio()
{
	auto* gm = GameManager::getInstance();
	_fa.musicGain = [gm] { return kLevelMusicGain * gm->_bgVolume; };
	_fa.sfxGain = [gm] { return gm->_sfxVolume; };
	_fa.musicPitchMul = [this](int key) { return key == 0 ? _editorMusicSpeed : 1.f; };
	_fa.musicOffsetMs = gm->_musicOffset;
}

// GJBaseGameLayer::activatedAudioTrigger 0x34cf80: a Song trigger becomes its channel's state, an SFX / SFX Edit trigger a
// state of its own, a Song Edit joins its channel's list (a stop ends the channel)
void PlayLayer::activatedAudioTrigger(EffectGameObject* t, float time)
{
	if (_processingAudioTriggers || _audioRecordOff) return;
	const AudioKeys k = audioKeys(t);
	switch (k.id)
	{
	case 1934:
	{
		AudioSongState& st = _ags.songChannels[k.songChannel];
		if (k.loadPrep)
		{
			if (st.trigger2)
			{
				st.trigger1 = st.trigger2;
				st.startTime = time;
			}
			st.trigger2 = nullptr;
		}
		else if (k.prep)
		{
			st.trigger2 = t;
			st.prepareTime = time;
		}
		else
		{
			st.trigger1 = t;
			st.startTime = time;
		}
		break;
	}
	case 3602:
	case 3603:
	{
		AudioSFXState s;
		const float p = gdPitchForIdx(k.speed);
		s.obj = t;
		s.instanceID = ++s_sfxInstance;
		s.startTime = time;
		s.positionTime = time;
		s.lastUpdateTime = time;
		s.speed = p;
		s.volume = k.volume;
		s.length = p * k.soundDuration * 1000.f;
		s.index = (int)_ags.sfxStates.size();
		s.loop = k.loop;
		_ags.sfxStates.push_back(s);
		break;
	}
	case 3605:
		if (k.stop)
		{
			_ags.songChannels[k.songChannel].trigger1 = nullptr;
			if (k.songChannel == 0) _ags.mainSongStopped = true;
		}
		else
			_ags.songEdits[k.songChannel].emplace_back(t, (double)time);
		break;
	}
}

// 0x34b7c0
void PlayLayer::activateSongTrigger(EffectGameObject* t)
{
	if (!practiceAudioGate()) return;
	activatedAudioTrigger(t, (float)_levelTime);
	if (_loadingStartPosition) return;
	if (_queueAudioTriggers)
	{
		_audioQueue.push_back(t);
		return;
	}
	const AudioKeys k = audioKeys(t);
	const int ch = k.songChannel;
	if (k.loadPrep)
		_fa.activateQueuedMusic(~ch);
	else
		_fa.queueStartMusic(songPath(k.soundID), gdPitchForIdx(k.speed), k.volume, k.loop, k.start, k.end, k.fadeIn,
							k.fadeOut, ~ch, ch, !k.prep, k.dontReset);
}

// 0x34ba10
void PlayLayer::activateSongEditTrigger(EffectGameObject* t)
{
	if (!practiceAudioGate()) return;
	activatedAudioTrigger(t, (float)_levelTime);
	if (_loadingStartPosition) return;
	if (_queueAudioTriggers)
	{
		_audioQueue.push_back(t);
		return;
	}
	const AudioKeys k = audioKeys(t);
	applySFXEditTrigger(k.songChannel, 2, k);
	if (k.targetGroup > 0) addProximityVolumeEffect(k.songChannel, 2, t);
}

// 0x34bd80
int PlayLayer::activateSFXTrigger(EffectGameObject* t)
{
	if (!practiceAudioGate()) return 0;
	const AudioKeys k = audioKeys(t);
	if (k.soundID <= 0) return 0;
	if (_sfxStepCommand != _commandIndex)
	{
		_sfxStepCommand = _commandIndex;
		_sfxStepCount = 0;
	}
	if (_sfxStepCount > 100) return 0;
	++_sfxStepCount;
	if (_loadingStartPosition)
	{
		activatedAudioTrigger(t, (float)_levelTime);
		return 0;
	}
	if (_queueAudioTriggers)
	{
		_audioQueue.push_back(t);
		return 0;
	}
	if (!k.ignoreVolumeTest && k.targetGroup > 0 && volumeForProximityEffect({k.targetGroup, k.centerGroup, t}) <= 0.f)
		return 0;
	const int ch = playSFXTrigger(t, k);
	if (ch > 0)
	{
		_ags.sfxTriggerChannels[k.uid].push_back(ch);
		if (k.targetGroup > 0) addProximityVolumeEffect(ch, 0, t);
	}
	return ch;
}

// 0x34bf90: the channels every SFX trigger of group 457 started, sfx group 455, and the channel of unique id 416
void PlayLayer::activateSFXEditTrigger(EffectGameObject* t)
{
	if (!practiceAudioGate()) return;
	if (_loadingStartPosition)
	{
		activatedAudioTrigger(t, (float)_levelTime);
		return;
	}
	if (_queueAudioTriggers)
	{
		_audioQueue.push_back(t);
		return;
	}
	const AudioKeys k = audioKeys(t);
	const bool applyDisabled = _audioApplyDisabled.count(t) != 0;
	if (k.groupID > 0)
		if (auto it = _groups.find(k.groupID); it != _groups.end() && !it->second._objects.empty())
		{
			std::set<int> chans;
			for (GameObject* o : it->second._objects)
				if (o && o->getID() == 3602)
					for (int c : _ags.sfxTriggerChannels[o->_uniqueID]) chans.insert(c);
			for (int c : chans)
			{
				if (!applyDisabled) applySFXEditTrigger(c, 0, k);
				if (k.targetGroup > 0) addProximityVolumeEffect(c, 0, t);
			}
		}
	if (k.sfxGroup > 0)
	{
		if (!applyDisabled) applySFXEditTrigger(k.sfxGroup, 1, k);
		if (k.targetGroup > 0) addProximityVolumeEffect(k.sfxGroup, 1, t);
	}
	if (k.sfxUniqueID > 0)
	{
		const int c = _fa.channelIDForUniqueID(k.sfxUniqueID);
		if (!applyDisabled) applySFXEditTrigger(c, 0, k);
	}
}

// 0x34c260: no return after a stop (speed / volume still apply)
void PlayLayer::applySFXEditTrigger(int id, int type, const AudioKeys& k)
{
	if (_isPracticeMode && !_practiceMusicSync && !isPlatformer()) return;
	if (k.stop || k.stopLoop) _fa.stopChannel(id, type, k.stopLoop, 0.f);
	if (k.changeSpeed) _fa.updateChannel(id, type, 1, k.duration, gdPitchForIdx(k.speed));
	if (k.changeVolume) _fa.updateChannel(id, type, 0, k.duration, k.volume);
}

// 0x34c580
void PlayLayer::addProximityVolumeEffect(int id, int type, EffectGameObject* t)
{
	const AudioKeys k = audioKeys(t);
	const AudioProx p{k.targetGroup, k.centerGroup, t};
	_ags.proximity.erase({id, type});
	_ags.proximity.insert({{id, type}, p});
	_fa.setChannelVolumeMod(id, type, volumeForProximityEffect(p));
}

// 0x34c460
void PlayLayer::updateProximityVolumeEffects()
{
	for (const auto& [key, p] : _ags.proximity) _fa.setChannelVolumeMod(key.first, key.second, volumeForProximityEffect(p));
}

// 0x34c740: the listener (camera centre / player 1 / player 2 / group 71's main object) against group 51's nearest
// object, between the near / medium / far volumes
float PlayLayer::volumeForProximityEffect(const AudioProx& p)
{
	if (!p.obj) return 1.f;
	const AudioKeys k = audioKeys(p.obj);
	const Size ws = Director::getInstance()->getVisibleSize();
	const float zoom = cameraZoom();
	const Vec2 cam = m_obCamPos + Vec2(ws.width, ws.height) / zoom * 0.5f;
	Vec2 lis;
	bool has = true, dual2 = false;
	if (k.camera)
		lis = cam;
	else if (k.p1)
	{
		lis = _player1->getPosition();
		dual2 = k.p2 && _isDualMode;
	}
	else if (k.p2)
		lis = (_isDualMode ? _player2 : _player1)->getPosition();
	else if (GameObject* c = tryGetMainObject(p.center))
		lis = c->getRealPosition();
	else
		has = false;
	auto grp = _groups.find(p.target);
	if (grp == _groups.end() || grp->second._objects.empty() || !has) return 1.f;
	const float nearD = 3.f * (float)k.distNear, medD = 3.f * (float)k.distMed + nearD, farD = 3.f * (float)k.distFar + medD;
	float d = getMinDistance(lis, p.target, nearD, k.proxMode);
	if (dual2 && d > nearD)
	{
		const float d2 = getMinDistance(_player2->getPosition(), p.target, nearD, k.proxMode);
		if (d2 <= d) d = d2;
	}
	float lo = k.volNear, hi = k.volFar, t, a, b;
	if (d <= nearD)
		t = 0.f;
	else if (d >= farD)
		t = 1.f;
	else
	{
		if (medD > 0.f)
		{
			if (d >= medD)
			{
				lo = k.volMed;
				hi = k.volFar;
				a = medD;
				b = farD;
			}
			else
			{
				lo = k.volNear;
				hi = k.volMed;
				a = nearD;
				b = medD;
			}
		}
		else
		{
			a = nearD;
			b = farD;
		}
		t = a != b ? (d - a) / (b - a) : 0.f;
	}
	return (hi - lo) * t + lo;
}

// 0x34cb10
float PlayLayer::getMinDistance(Vec2 p, int group, float stopAt, int mode)
{
	float m = 2147483648.0f;
	auto grp = _groups.find(group);
	if (grp == _groups.end()) return m;
	for (GameObject* o : grp->second._objects)
	{
		if (!o || !o->_toggledOn) continue;   // m_isGroupDisabled
		const Vec2 q = o->getRealPosition();
		float v;
		switch (mode)
		{
		case 1: v = std::fabs(q.x - p.x); break;
		case 2: v = q.x - p.x; break;
		case 3: v = p.x - q.x; break;
		case 4: v = std::fabs(q.y - p.y); break;
		case 5: v = q.y - p.y; break;
		case 6: v = p.y - q.y; break;
		default: v = p.distance(q); break;
		}
		m = std::min(m, v);
		if (stopAt >= m) break;
	}
	return m;
}

// GameManager::playSFXTrigger 0x276b50: the speed / pitch / volume variances in MSVC rand() order, then
// playEffectAdvanced on the sfx group
int PlayLayer::playSFXTrigger(EffectGameObject* t, const AudioKeys& k)
{
	(void)t;
	std::string path = MusicDownloadManager::getInstance()->existingSFXPath(k.soundID);
	if (path.empty()) MusicDownloadManager::getInstance()->downloadSFX(k.soundID);
	auto r = [] { return (float)GameToolbox::crand() / 32767.f; };
	float speed = gdPitchForIdx(k.speed), vol = k.volume;
	if (k.speedVar > 0)
	{
		if (k.pitchSteps)
			speed = gdPitchForIdx((int)(std::round((r() * 2.f - 1.f) * (float)k.speedVar) + (float)k.speed));
		else
		{
			const float lo = gdPitchForIdx(k.speed - k.speedVar), hi = gdPitchForIdx(k.speed + k.speedVar);
			speed = r() * (hi - lo) + lo;
		}
	}
	if (k.pitchVar > 0)   // the pitch-shift DSP is not modelled: its draws keep the rand() order
	{
		if (k.pitchSteps) (void)r();
		else (void)r();
	}
	if (k.volumeVar > 0.f)
	{
		const float x = std::fmin(2.f, (r() * 2.f - 1.f) * k.volumeVar + vol);
		vol = x < 0.f ? 0.f : std::fmin(2.f, (r() * 2.f - 1.f) * k.volumeVar + vol);
	}
	const int uniqueID = k.sfxUniqueID > 0 ? k.sfxUniqueID : -k.uid;
	const int effectID = k.unique ? uniqueID : 0;
	return _fa.playEffectAdvanced(path, speed, vol, k.start, k.end, k.fadeIn, k.fadeOut, k.loop, effectID, k.override, 0,
								  uniqueID, k.minInterval, k.sfxGroup);
}

// GJBaseGameLayer::processSongState 0x34f640: a channel's song position at `levelTime` from its start, through the Song
// Edit speed ramps (each a trapezoid), and its speed / volume there with the rest of the ramps as tweens
bool PlayLayer::processSongState(int ch, float spawnDelay, float levelTime, int songOffset, float volume, float speed,
								 std::vector<std::pair<EffectGameObject*, double>>* states, EffectGameObject* obj)
{
	int off = songOffset;
	float spd = speed;
	bool tail = true;
	auto& delay = _ags.spawnDelay;
	if (states && !states->empty())
	{
		EffectGameObject *lastS = nullptr, *lastV = nullptr;
		for (auto& [e, time] : *states)
		{
			delay[e] = (float)time;
			if (time < (double)spawnDelay) continue;
			const AudioKeys k = audioKeys(e);
			if (k.stop)
			{
				_fa.stopAndRemoveMusic(ch);
				return false;
			}
			if (k.changeSpeed)
			{
				if (lastS)
				{
					const AudioKeys l = audioKeys(lastS);
					float dur = l.duration;
					const float dt = (float)(time - (double)delay[lastS]);
					const float target = gdPitchForIdx(l.speed);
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
			if (k.changeVolume)
			{
				if (lastV)
				{
					const AudioKeys l = audioKeys(lastV);
					const float dur = l.duration, dt = delay[e] - delay[lastV];
					float v = l.volume;
					if (dur > 0.f && dur > dt) v = (dt / dur) * (v - volume) + volume;
					volume = v;
				}
				lastV = e;
			}
		}
		if (lastS)
		{
			const AudioKeys l = audioKeys(lastS);
			float dur = l.duration;
			const float dt = levelTime - delay[lastS];
			const float target = gdPitchForIdx(l.speed);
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
			_fa.st.tweens[2].erase({ch, 1});
			_fa.setChannelPitch(ch, 2, p);
			if (left > 0.f)
			{
				GDAudio::Tween tw;
				tw.duration = left;
				tw.from = _fa.st.pitch[2][ch];
				tw.to = target;
				tw.value = tw.from;
				_fa.st.tweens[2].emplace(std::make_pair(ch, 1), tw);
			}
			tail = false;
		}
		if (lastV)
		{
			const AudioKeys l = audioKeys(lastV);
			const float dur = l.duration, dt = levelTime - delay[lastV], to = l.volume;
			float v = to, left = 0.f;
			if (dur > 0.f && dur > dt)
			{
				left = dur - dt;
				v = (dt / dur) * (to - volume) + volume;
			}
			_fa.st.tweens[2].erase({ch, 0});
			_fa.setChannelVolume(ch, 2, v);
			if (left > 0.f)
			{
				GDAudio::Tween tw;
				tw.duration = left;
				tw.from = _fa.st.vol[2][ch];
				tw.to = to;
				tw.value = tw.from;
				_fa.st.tweens[2].emplace(std::make_pair(ch, 0), tw);
			}
		}
	}
	if (tail) off = (int)((float)((levelTime - spawnDelay) * spd) * 1000.f + (float)off);
	if (obj)
	{
		const AudioKeys o = audioKeys(obj);
		if (o.loop && o.end > 0)
			if (GDAudio::Channel* c = _fa.musicChannel(ch); c && c->loopPoints && c->loopEnd > c->loopStart)
				off = c->loopStart + (int)((unsigned)(off - c->loopStart) % (unsigned)(c->loopEnd - c->loopStart));
		if (o.dontReset) return true;
	}
	else if (_levelSettings.dontReset)
		return true;
	_fa.setMusicTimeMS(off, ch, 0);
	if (ch == 0) _songClock = (float)(off + _fa.musicOffsetMs) / 1000.f;
	return true;
}

// GJBaseGameLayer::processActivatedAudioTriggers 0x34da60: every channel's song from its last Song trigger at the place
// and speed / volume it reached by `levelTime` (the level's song when no channel-0 Song trigger ran and it was not
// stopped), then the SFX still sounding, restarted mid-sound, and the SFX Edits still fading. Heard at resumeAudio.
void PlayLayer::processActivatedAudioTriggers(float levelTime)
{
	_processingAudioTriggers = true;
	std::set<int> keep;
	bool other = false;
	for (auto& [ch, st] : _ags.songChannels)
	{
		if (st.trigger2) activateSongTrigger(st.trigger2);
		if (EffectGameObject* o = st.trigger1)
		{
			const AudioKeys k = audioKeys(o);
			_ags.spawnDelay[o] = (float)st.startTime;
			const float spd = gdPitchForIdx(k.speed), vol = k.volume;
			_fa.loadMusic(songPath(k.soundID), spd, vol, k.loop, ch, k.dontReset);
			if (k.loop && (k.start > 0 || k.end > 0))
			{
				_fa.st.tweens[2].erase({ch, 0});
				_fa.st.tweens[2].erase({ch, 1});
				_fa.setMusicLoop(ch, true);
				int end = k.end;
				if (GDAudio::Channel* c = _fa.musicChannel(ch))
				{
					if (k.start > 0 && end <= 0) end = c->loopPoints ? c->loopEnd : (int)GDAudio::soundLengthMs(c->path);
					if (k.start > 0 || end > 0) _fa.startMusic(k.start, end, 0, 0, true, ch, true);
				}
			}
			if (processSongState(ch, (float)st.startTime, levelTime, k.start, vol, spd,
								 _ags.songEdits.count(ch) ? &_ags.songEdits[ch] : nullptr, o))
				keep.insert(ch);
		}
		if (ch == 0 && (st.trigger1 || st.startTime > 0.0)) other = true;
	}
	if (!other && !_ags.mainSongStopped)
	{
		_fa.loadMusic(getLevel()->getAudioPath(), 1.f, 1.f, isPlatformer(), 0, _levelSettings.dontReset);
		if (processSongState(0, 0.f, levelTime, (int)(float)(_levelSettings.songOffset * 1000.0), 1.f, 1.f,
							 _ags.songEdits.count(0) ? &_ags.songEdits[0] : nullptr, nullptr))
			keep.insert(0);
	}
	_fa.stopMusicNotInSet(keep);

	// ---- the SFX
	std::unordered_map<int, int> stateIndices;            // canProcessSFX: unique key -> state index
	std::unordered_map<int, float> times;                 // canProcessSFX: unique key -> last start
	std::unordered_map<int, std::vector<int>> byUID;      // trigger uniqueID -> instance ids
	std::unordered_map<int, int> instanceIndex;           // instance id -> state index
	std::unordered_map<int, std::vector<int>> byGroup;    // sfx group -> instance ids
	std::unordered_map<int, Fade> speedFades, volumeFades;
	auto& states = _ags.sfxStates;
	for (AudioSFXState& s : states)
	{
		const AudioKeys k = audioKeys(s.obj);
		if (k.id == 3602)
		{
			if (canProcessSFX(s, k, stateIndices, times, states))
			{
				byUID[k.uid].push_back(s.instanceID);
				instanceIndex[s.instanceID] = s.index;
				if (k.sfxGroup > 0) byGroup[k.sfxGroup].push_back(s.instanceID);
			}
			else
				s.processed = true;
			continue;
		}
		if (k.id != 3603) continue;
		std::vector<int> targets;   // (an unordered_set in GD: each instance once)
		auto add = [&](const std::vector<int>& ids) {
			for (int id : ids)
				if (std::find(targets.begin(), targets.end(), id) == targets.end()) targets.push_back(id);
		};
		if (k.groupID > 0)
			if (auto g = _groups.find(std::min(k.groupID, 9999)); g != _groups.end())
				for (GameObject* x : g->second._objects)
					if (x && x->getID() == 3602)
						if (auto it = byUID.find(x->_uniqueID); it != byUID.end()) add(it->second);
		if (k.sfxUniqueID > 0)
			if (auto it = stateIndices.find(k.sfxUniqueID); it != stateIndices.end())
				if (auto b = byUID.find(states[(size_t)it->second].obj->_uniqueID); b != byUID.end()) add(b->second);
		for (int id : targets)
			if (auto it = instanceIndex.find(id); it != instanceIndex.end())
				processSFXState(states[(size_t)it->second], &s, &k, 0, levelTime);
		if (k.sfxGroup > 0)
		{
			targets.clear();
			if (auto b = byGroup.find(k.sfxGroup); b != byGroup.end()) add(b->second);
			for (int id : targets)
				if (auto it = instanceIndex.find(id); it != instanceIndex.end())
					processSFXState(states[(size_t)it->second], &s, &k, 1, levelTime);
			if (k.changeSpeed) groupFade(s, k, s.speed, speedFades);
			if (k.changeVolume) groupFade(s, k, s.volume, volumeFades);
		}
	}
	for (int n = 0; n < 2; ++n)
		for (auto& [g, f] : n == 0 ? speedFades : volumeFades)
		{
			float v = f.target;
			if (f.start + f.duration > (double)levelTime)
				v = (float)((double)(float)(levelTime - f.start) / f.duration * (double)(float)(f.target - f.from) + (double)f.from);
			_fa.updateChannel(g, 1, n == 0 ? 1 : 0, 0.f, v);
		}
	for (AudioSFXState& s : states)
	{
		processSFXState(s, nullptr, nullptr, 0, levelTime);
		EffectGameObject* o = s.obj;
		const AudioKeys k = audioKeys(o);
		if (k.id == 3602 && !s.processed)
		{
			_fa.st.elapsed = (float)s.startTime;
			// (the trigger's end moved back by the time played, for a fade out that ends where it would have)
			const std::string savedEnd = o->_props.count(410) ? o->_props[410] : std::string();
			const bool hadEnd = o->_props.count(410) != 0;
			if (!k.loop && k.fadeOut != 0)
			{
				int end = k.end;
				if (end <= 0) end = (int)(k.soundDuration * 1000.0 * (k.speed ? gdPitchForIdx(k.speed) : 1.0));
				o->setProp(410, std::to_string((int)((double)end - s.playPosition)));
			}
			const int ch = activateSFXTrigger(o);
			if (hadEnd) o->setProp(410, savedEnd);
			else if (!k.loop && k.fadeOut != 0) o->setProp(410, "0");
			if (ch > 0)
			{
				_fa.st.tweens[0].erase({ch, 1});
				_fa.setChannelPitch(ch, 0, s.speed);
				_fa.st.tweens[0].erase({ch, 0});
				_fa.setChannelVolume(ch, 0, s.volume);
				if (auto it = _fa.channels.find(ch); it != _fa.channels.end())
				{
					GDAudio::Channel& c = it->second;
					if (k.loop && !s.loop)
					{
						c.loop = false;
						if (c.audioId != -1) AudioEngine::setLoop(c.audioId, false);
					}
					const double ms = (double)k.start + s.playPosition -
									  (double)(int)((float)(int)std::floor(s.playPosition / s.length) * s.length);
					const double sec = (double)(unsigned)(int)ms / 1000.0;
					if (c.audioId != -1)
					{
						AudioEngine::stop(c.audioId);
						c.audioId = -1;
					}
					c.pendingPos = sec;
				}
			}
		}
		else if (k.id == 3603)
		{
			const float d = k.duration;
			const float left = (d + _ags.spawnDelay[o]) - levelTime;
			const bool disabled = left < 0.f;
			const std::string saved = o->_props.count(10) ? o->_props[10] : std::string();
			const bool had = o->_props.count(10) != 0;
			o->setProp(10, std::to_string(left));
			if (disabled) _audioApplyDisabled.insert(o);
			if (k.targetGroup > 0 || !disabled) activateSFXEditTrigger(o);
			_audioApplyDisabled.erase(o);
			if (had) o->setProp(10, saved);
			else o->setProp(10, "0");
		}
	}
	states.clear();
	_fa.st.elapsed = levelTime;
	_processingAudioTriggers = false;
}

// GJBaseGameLayer::processQueuedAudioTriggers 0x345a70
void PlayLayer::processQueuedAudioTriggers()
{
	_queueAudioTriggers = false;
	std::vector<EffectGameObject*> queue;
	queue.swap(_audioQueue);
	for (EffectGameObject* t : queue)
		switch (t->getID())
		{
		case 1934: activateSongTrigger(t); break;
		case 3602: activateSFXTrigger(t); break;
		case 3603: activateSFXEditTrigger(t); break;
		case 3605: activateSongEditTrigger(t); break;
		}
}

// resetLevelVariables: the audio state of the attempt (the trigger -> channel map and the Options trigger's audio flags,
// set only by GJGameState's constructor, stay)
void PlayLayer::resetAudioVariables()
{
	_ags.mainSongStopped = false;
	_queueAudioTriggers = false;
	_audioQueue.clear();
	_ags.songChannels.clear();
	_ags.songEdits.clear();
	_ags.sfxStates.clear();
	_ags.proximity.clear();
}

// PlayLayer::prepareMusic 0x51ad50: the level song loaded (paused) at the level time
void PlayLayer::prepareMusic()
{
	if (!practiceAudioGate() || _player1->isDead()) return;
	if (_isEditor && !_editorMusicForced && !GameManager::getInstance()->getGameVariable("0002")) return;
	if (_useMetering) buildAudioEnvelope();
	const std::string song = getLevel()->getAudioPath();
	_fa.loadMusic(song, 1.f, 1.f, isPlatformer(), 0, _levelSettings.dontReset);
	const float t = (float)_levelTime + (_activeStartPos ? 0.f : _editorSongStart);
	const float ms = (float)((_levelSettings.songOffset + t) * 1000.0);
	if (!_levelSettings.dontReset) _fa.setMusicTimeMS((int)ms, 0, 0);
	_songAudioPath = song;
	_songClock = (float)((int)ms + _fa.musicOffsetMs) / 1000.f;
	_musicPrepared = true;
}

// PlayLayer::startMusic 0x51aed0: the queued audio triggers of the reset play, the music fades in (kA15), and from a
// start position the activated audio is rebuilt and the start position's checkpoint taken
void PlayLayer::startMusic()
{
	if (_player1->isDead() || !_gameStarted) return;
	if (_activeStartPos && _startPosCheckpoints.contains(_activeStartPos->_uniqueID)) return;
	if (!_musicPrepared) prepareMusic();
	processQueuedAudioTriggers();
	updateProximityVolumeEffects();
	if (_levelTime <= 0.0 && _levelSettings.fadeIn && practiceAudioGate()) _fa.fadeInMusic(2.f);
	if (_activeStartPos)
	{
		if (practiceAudioGate())
		{
			pauseAudio();
			processActivatedAudioTriggers((float)_levelTime);
		}
		if (!_startPosCheckpoints.contains(_activeStartPos->_uniqueID))
		{
			CheckpointObject* c = createCheckpoint();   // (autoreleased: the cache keeps it until freeCheckpoints)
			if (c) c->retain();
			_startPosCheckpoints[_activeStartPos->_uniqueID] = {c, _startPosSongTime};
		}
	}
	_musicPrepared = false;
	_resumeAudioPending = true;
}

// the per-frame audio: GJBaseGameLayer::update's proximity / 1 s song-state cleanup, and FMODAudioEngine::update
void PlayLayer::stepGameAudio(float realDt)
{
	_fa.musicOffsetMs = GameManager::getInstance()->_musicOffset;
	_fa.update(realDt);
	_songAudioID = _fa.musicAudioId(0);
	if (GDAudio::Channel* c = _fa.musicChannel(0); c && c->path != _songAudioPath)
	{
		_songAudioPath = c->path;   // a Song trigger's file on channel 0: its own metering
		_audioEnvBuilt = false;
		_useMetering = true;
		_songClock = (float)c->pendingPos;
	}
	_musicRunning = _songAudioID != -1 && !_fa.allPaused && _fa.isMusicPlaying(0);
}

// GJBaseGameLayer::update 0x3406d0, after the steps: the proximity volumes, and every 1 s the Song Edit lists of channels
// no longer playing go
void PlayLayer::audioAfterStep(float dt)
{
	updateProximityVolumeEffects();
	_songTriggerInterval += dt;
	if (_songTriggerInterval >= 1.f)
	{
		_songTriggerInterval = 0.f;
		for (auto it = _ags.songEdits.begin(); it != _ags.songEdits.end();)
			if (!_fa.isMusicPlaying(it->first)) it = _ags.songEdits.erase(it);
			else ++it;
	}
}
