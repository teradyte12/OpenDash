#include "GDAudio.h"

#include "axmol/audio/AudioDecoder.h"
#include "axmol/audio/AudioDecoderManager.h"
#include "axmol/audio/AudioEngine.h"
#include "axmol/platform/FileUtils.h"
#include <algorithm>
#include <climits>
#include <cmath>

using ax::AudioEngine;

std::string gdSfxSegmentFile(const std::string& path, int startMs, int endMs);   // PlayLayer.cpp

namespace
{
int s_nextChannel = 1;   // dword_1408FE35C

float get(const std::unordered_map<int, float>& m, int k, float d)
{
	auto it = m.find(k);
	return it != m.end() ? it->second : d;
}
}

double GDAudio::soundLengthMs(const std::string& path)
{
	static std::unordered_map<std::string, double> cache;
	if (auto it = cache.find(path); it != cache.end()) return it->second;
	double ms = 0.0;
	if (ax::AudioDecoder* dec = ax::AudioDecoderManager::createDecoder(path))
	{
		if (dec->open(path))
		{
			if (const uint32_t rate = dec->getSampleRate()) ms = (double)dec->getTotalFrames() * 1000.0 / (double)rate;
			dec->close();
		}
		ax::AudioDecoderManager::destroyDecoder(dec);
	}
	cache[path] = ms;
	return ms;
}

// FMODAudioEngine::reverbToString 0x5da00
std::string GDAudio::reverbToString(int preset)
{
	static const char* const kNames[kReverbPresets] = {
		"GENERIC", "PADDEDCELL", "ROOM", "BATHROOM", "LIVINGROOM", "STONEROOM", "AUDITORIUM", "CONCERTHALL",
		"CAVE", "ARENA", "HANGAR", "CARPETTEDHALLWAY", "HALLWAY", "STONECORRIDOR", "ALLEY", "FOREST",
		"CITY", "MOUNTAINS", "QUARRY", "PLAIN", "PARKINGLOT", "SEWERPIPE", "UNDERWATER"};
	return preset >= 0 && preset < kReverbPresets ? kNames[preset] : "NA";
}

// FMODAudioEngine::updateReverb 0x5d140: setParameterFloat(0..11) per preset (the reverbToString order)
const GDAudio::ReverbParams& GDAudio::reverbParams(int preset)
{
	static const ReverbParams kParams[kReverbPresets] = {
		{1500.f, 7.f, 11.f, 5000.f, 83.f, 100.f, 100.f, 250.f, 0.f, 14500.f, 96.f, -8.f},     // GENERIC
		{170.f, 1.f, 2.f, 5000.f, 10.f, 100.f, 100.f, 250.f, 0.f, 160.f, 84.f, -7.8f},        // PADDEDCELL
		{400.f, 2.f, 3.f, 5000.f, 83.f, 100.f, 100.f, 250.f, 0.f, 6050.f, 88.f, -9.4f},       // ROOM
		{1500.f, 7.f, 11.f, 5000.f, 54.f, 100.f, 60.f, 250.f, 0.f, 2900.f, 83.f, 0.5f},       // BATHROOM
		{500.f, 3.f, 4.f, 5000.f, 10.f, 100.f, 100.f, 250.f, 0.f, 160.f, 58.f, -19.f},        // LIVINGROOM
		{2300.f, 12.f, 17.f, 5000.f, 64.f, 100.f, 100.f, 250.f, 0.f, 7800.f, 71.f, -8.5f},    // STONEROOM
		{4300.f, 20.f, 30.f, 5000.f, 59.f, 100.f, 100.f, 250.f, 0.f, 5850.f, 64.f, -11.7f},   // AUDITORIUM
		{3900.f, 20.f, 29.f, 5000.f, 70.f, 100.f, 100.f, 250.f, 0.f, 5650.f, 80.f, -9.8f},    // CONCERTHALL
		{2900.f, 15.f, 22.f, 5000.f, 100.f, 100.f, 100.f, 250.f, 0.f, 20000.f, 59.f, -11.3f}, // CAVE
		{7200.f, 20.f, 30.f, 5000.f, 33.f, 100.f, 100.f, 250.f, 0.f, 4500.f, 80.f, -9.6f},    // ARENA
		{10000.f, 20.f, 30.f, 5000.f, 23.f, 100.f, 100.f, 250.f, 0.f, 3400.f, 72.f, -7.4f},   // HANGAR
		{300.f, 2.f, 30.f, 5000.f, 10.f, 100.f, 100.f, 250.f, 0.f, 500.f, 56.f, -24.f},       // CARPETTEDHALLWAY
		{1500.f, 7.f, 11.f, 5000.f, 59.f, 100.f, 100.f, 250.f, 0.f, 7800.f, 87.f, -5.5f},     // HALLWAY
		{270.f, 13.f, 20.f, 5000.f, 79.f, 100.f, 100.f, 250.f, 0.f, 9000.f, 86.f, -6.f},      // STONECORRIDOR
		{1500.f, 7.f, 11.f, 5000.f, 86.f, 100.f, 100.f, 250.f, 0.f, 8300.f, 80.f, -9.8f},     // ALLEY
		{1500.f, 162.f, 88.f, 5000.f, 54.f, 79.f, 100.f, 250.f, 0.f, 760.f, 94.f, -12.3f},    // FOREST
		{1500.f, 7.f, 11.f, 5000.f, 67.f, 50.f, 100.f, 250.f, 0.f, 4050.f, 66.f, -26.f},      // CITY
		{1500.f, 300.f, 100.f, 5000.f, 21.f, 27.f, 100.f, 250.f, 0.f, 1220.f, 82.f, -24.f},   // MOUNTAINS
		{1500.f, 61.f, 25.f, 5000.f, 83.f, 100.f, 100.f, 250.f, 0.f, 3400.f, 100.f, -5.f},    // QUARRY
		{1500.f, 179.f, 100.f, 5000.f, 50.f, 21.f, 100.f, 250.f, 0.f, 1670.f, 65.f, -28.f},   // PLAIN
		{1700.f, 8.f, 12.f, 5000.f, 100.f, 100.f, 100.f, 250.f, 0.f, 20000.f, 56.f, -19.5f},  // PARKINGLOT
		{2800.f, 14.f, 21.f, 5000.f, 14.f, 80.f, 60.f, 250.f, 0.f, 3400.f, 66.f, 1.2f},       // SEWERPIPE
		{1500.f, 7.f, 11.f, 5000.f, 10.f, 100.f, 100.f, 250.f, 0.f, 500.f, 92.f, 7.f},        // UNDERWATER
	};
	return kParams[preset >= 0 && preset < kReverbPresets ? preset : 0];
}

// 0x5d140 (the DSP itself is not modelled)
void GDAudio::updateReverb(int preset, bool force)
{
	if (reverbPreset == preset && !force) return;
	reverbPreset = preset;
}

// FMODAudioEngine::registerChannel 0x606d0
int GDAudio::registerChannel(Channel&& c, int channelID, int effectID)
{
	if (!channelID) channelID = s_nextChannel++;
	c.effectID = effectID;
	const float vol = c.volume, pitch = c.speed > 0.f ? c.speed : 1.f;
	channels[channelID] = std::move(c);
	st.vol[0][channelID] = vol;
	st.volMod[0][channelID] = 1.f;
	st.pitch[0][channelID] = pitch;
	if (effectID) effectToChannel[effectID] = channelID;
	return channelID;
}

// the channel end callback (sub_14005C7A0 -> channelStopped -> unregisterChannel): the channel's own entries and the
// music that played on it go; its volume / pitch map entries stay
void GDAudio::channelStopped(int id)
{
	auto it = channels.find(id);
	if (it == channels.end()) return;
	if (it->second.audioId != -1) AudioEngine::stop(it->second.audioId);
	if (const int e = it->second.effectID)
		if (auto m = effectToChannel.find(e); m != effectToChannel.end() && m->second == id) effectToChannel.erase(m);
	stoppedChannels.erase(id);
	channels.erase(it);
	for (auto m = music.begin(); m != music.end();)
		if (m->second.channelID == id) m = music.erase(m);
		else ++m;
}

int GDAudio::channelIDForUniqueID(int effectID) const
{
	auto it = effectToChannel.find(effectID);
	return it != effectToChannel.end() ? it->second : 0;
}

void GDAudio::ensureGroup(int group)   // getChannelGroup 0x5f6c0: a new group starts at volume / volumeMod / pitch 1
{
	st.vol[1].try_emplace(group, 1.f);
	st.volMod[1].try_emplace(group, 1.f);
	st.pitch[1].try_emplace(group, 1.f);
}

void GDAudio::setLoopPoints(Channel& c, int startMs, int endMs)
{
	const std::string seg = gdSfxSegmentFile(c.path, startMs, endMs);
	if (seg.empty()) return;
	double pos = c.pendingPos;
	if (c.audioId != -1)
	{
		pos = (double)AudioEngine::getCurrentTime(c.audioId) + c.fileStart;
		AudioEngine::stop(c.audioId);
		c.audioId = -1;
	}
	c.loopPoints = true;
	c.loopStart = startMs;
	c.loopEnd = endMs;
	c.file = seg;
	c.fileStart = startMs / 1000.0;
	c.pendingPos = std::max(pos, c.fileStart);
}

void GDAudio::setPosition(Channel& c, double sec)
{
	if (c.audioId != -1 && AudioEngine::setCurrentTime(c.audioId, (float)std::max(0.0, sec - c.fileStart))) return;
	if (c.audioId != -1)   // still loading: made again at the position
	{
		AudioEngine::stop(c.audioId);
		c.audioId = -1;
	}
	c.pendingPos = sec;
}

// FMODAudioEngine::playEffectAdvanced 0x5faf0 (no pitch-shift DSP, no reverb)
int GDAudio::playEffectAdvanced(const std::string& path, float speed, float volume, int start, int end, int fadeIn,
								int fadeOut, bool loop, int effectID, bool override, int channelID, int uniqueID,
								float minInterval, int group)
{
	if (sfxGain && sfxGain() <= 0.f && !loop) return 0;
	if (minInterval > 0.f)
	{
		auto it = st.intervals.find(uniqueID);
		if (it != st.intervals.end() && minInterval > st.elapsed - it->second) return 0;
		st.intervals[uniqueID] = st.elapsed;
	}
	const float v = std::fmin(2.f, volume);
	if (effectID)
		if (const int c = channelIDForUniqueID(effectID); c > 0)
		{
			if (!override) return c;
			if (stoppedChannels.count(c)) effectToChannel.erase(effectID);
			else stopChannelNow(c);
		}
	if (path.empty() || !ax::FileUtils::getInstance()->isFileExist(path)) return 0;
	if (group > 0) ensureGroup(group);
	Channel ch;
	ch.path = ch.file = path;
	ch.speed = speed > 0.f ? speed : 1.f;
	ch.volume = v;
	ch.loop = loop;
	ch.uniqueID = uniqueID;
	ch.group = group;
	if (start > 0) ch.pendingPos = start / 1000.0;
	int len = end > 0 ? std::max(end - start, 0) : 0;
	if (len > 0 || fadeIn > 0 || fadeOut > 0)
	{
		if (fadeIn > 0)
		{
			ch.fade.push_back({0.0, 0.f});
			ch.fade.push_back({(double)((float)fadeIn / 1000.f), 1.f});
		}
		if (len <= 0 && fadeOut > 0) len = (int)soundLengthMs(path) - start;
		if (!loop)
		{
			const float secs = ((float)len / speed) / 1000.f;
			if (end > 0) ch.stopAt = secs;
			if (fadeOut > 0)
			{
				ch.fade.push_back({(double)(secs - (float)fadeOut / 1000.f), 1.f});
				ch.fade.push_back({(double)secs, 0.f});
			}
		}
		std::stable_sort(ch.fade.begin(), ch.fade.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
	}
	if (loop)
	{
		if (start > 0) setLoopPoints(ch, start, end > 0 ? end : (int)soundLengthMs(path));
		else if (end > 0) setLoopPoints(ch, 0, end);
	}
	const int id = registerChannel(std::move(ch), channelID, effectID);
	Channel& c = channels[id];
	c.paused = false;
	sync(id, c);
	return id;
}

bool GDAudio::preloadMusic(const std::string& path, int musicID)   // 0x65730
{
	const bool exists = !path.empty() && ax::FileUtils::getInstance()->isFileExist(path);
	if (auto it = music.find(musicID); it != music.end() && it->second.path == path) return exists;
	stopAndRemoveMusic(musicID);
	Music m;
	m.path = path;
	m.ogg = path.find(".ogg") != std::string::npos;
	music[musicID] = m;
	return exists;
}

// FMODAudioEngine::loadMusic 0x62ec0: the channel is made paused
void GDAudio::loadMusic(const std::string& path, float speed, float volume, bool loop, int musicID, bool dontReset)
{
	if (!(dontReset && isPersistentMatchPlaying(path, musicID)))
	{
		preloadMusic(path, musicID);
		Music& m = music[musicID];
		if (!m.channelID || !channels.count(m.channelID))
		{
			Channel c;
			c.music = true;
			c.path = c.file = path;
			c.paused = true;
			c.speed = speed;
			c.volume = volume;
			m.channelID = registerChannel(std::move(c), 0, 0);
		}
	}
	music[musicID].dontReset = dontReset;
	st.tweens[2].erase({musicID, 0});
	st.tweens[2].erase({musicID, 1});
	st.vol[2][musicID] = volume;
	st.pitch[2][musicID] = speed;
	st.volMod[2].try_emplace(musicID, 1.f);
	if (Channel* c = musicChannel(musicID))
	{
		c->loop = loop;
		if (c->audioId != -1) AudioEngine::setLoop(c->audioId, loop || c->loopPoints);
	}
}

// 0x64fa0: + m_musicOffset, + 40 ms unless an ogg
void GDAudio::setMusicTimeMS(int ms, int musicID, int extraMs)
{
	auto it = music.find(musicID);
	if (it == music.end()) return;
	if (Channel* c = musicChannel(musicID))
		setPosition(*c, (double)(ms + extraMs + musicOffsetMs + (it->second.ogg ? 0 : 40)) / 1000.0);
}

// FMODAudioEngine::startMusic 0x63270
void GDAudio::startMusic(int start, int end, int fadeIn, int fadeOut, bool loop, int musicID, bool noResume)
{
	st.tweens[2].erase({musicID, 0});
	st.tweens[2].erase({musicID, 1});
	Channel* c = musicChannel(musicID);
	if (!c) return;
	auto resume = [&] {
		if (!noResume) c->paused = false;
	};
	if (start <= 0 && end <= 0 && fadeIn <= 0 && fadeOut <= 0) return resume();
	const double len = soundLengthMs(c->path);
	c->loop = loop;
	if (c->audioId != -1) AudioEngine::setLoop(c->audioId, loop || c->loopPoints);
	const float pitch = get(st.pitch[2], musicID, 1.f);
	const double clock = c->clock;
	auto loopPts = [&] {
		if (start > 0)
		{
			if (end <= 0) end = c->loopPoints ? c->loopEnd : (int)len;
		}
		else if (end <= 0)
			return resume();
		setLoopPoints(*c, start, end);
		resume();
	};
	if (end <= 0 && fadeIn <= 0 && fadeOut <= 0)
	{
		if (!loop) return resume();
		return loopPts();
	}
	if (fadeIn > 0)
	{
		c->fade.push_back({clock, 0.f});
		c->fade.push_back({clock + (double)((float)fadeIn / 1000.f), 1.f});
	}
	if (loop)
	{
		std::stable_sort(c->fade.begin(), c->fade.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
		return loopPts();
	}
	float secs = 0.f;
	bool toFade = false;
	if (end > 0)
	{
		end -= start;
		if (end < 0)
		{
			secs = (float)(((len - (double)start) / pitch) / 1000.0);
			toFade = true;
		}
	}
	else if (fadeOut <= 0)
		return resume();
	if (!toFade)
	{
		if (end)
		{
			secs = ((float)end / pitch) / 1000.f;
			if (end > 0) c->stopAt = clock + secs;
		}
		else
			secs = (float)(((len - (double)start) / pitch) / 1000.0);
	}
	if (fadeOut > 0)
	{
		c->fade.push_back({clock + (double)(secs - (float)fadeOut / 1000.f), 1.f});
		c->fade.push_back({clock + (double)secs, 0.f});
	}
	std::stable_sort(c->fade.begin(), c->fade.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
	resume();
}

// 0x636f0
void GDAudio::queueStartMusic(const std::string& path, float pitch, float volume, bool loop, int start, int end,
							  int fadeIn, int fadeOut, int musicID, int channelID, bool noPrepare, bool dontReset)
{
	if (isPersistentMatchPlaying(path, channelID)) return;
	Queued q;
	q.path = path;
	q.pitch = pitch;
	q.volume = volume;
	q.start = start;
	q.end = end;
	q.fadeIn = fadeIn;
	q.fadeOut = fadeOut;
	q.loop = loop;
	q.musicID = musicID;
	q.stopMusic = true;
	q.channelID = channelID;
	q.noPrepare = noPrepare;
	q.status = 0;
	q.dontReset = dontReset;
	q.sound = preloadMusic(path, musicID);
	st.q1[musicID] = q;
	st.q2.erase(musicID);
}

// 0x64320: loaded and positioned on one update, started (or kept prepared) on the next
void GDAudio::updateQueuedMusic()
{
	for (auto it = st.q1.begin(); it != st.q1.end();)
	{
		Queued& e = it->second;
		if (!e.sound || (e.dontReset && isPersistentMatchPlaying(e.path, e.channelID)))
		{
			it = st.q1.erase(it);
			continue;
		}
		if (e.status == 0)
		{
			loadMusic(e.path, e.pitch, e.volume, e.loop, e.musicID, e.dontReset);
			auto m = music.find(e.musicID);
			if (Channel* c = musicChannel(e.musicID); c && m != music.end())
				setPosition(*c, (double)(e.start + musicOffsetMs + (m->second.ogg ? 0 : 40)) / 1000.0);
			e.status = 1;
			++it;
			continue;
		}
		const Queued q = e;
		it = st.q1.erase(it);
		if (q.status == 1)
		{
			if (q.noPrepare) triggerQueuedMusic(q);
			else st.q2[q.musicID] = q;
		}
	}
}

// 0x64620
void GDAudio::triggerQueuedMusic(Queued q)
{
	if (q.stopMusic)
	{
		stopAndRemoveMusic(q.channelID);
		swapMusicIndex(q.musicID, q.channelID);
		q.musicID = q.channelID;
	}
	startMusic(q.start, q.end, q.fadeIn, q.fadeOut, q.loop, q.musicID, false);
}

// 0x64960
void GDAudio::activateQueuedMusic(int musicID)
{
	if (auto it = st.q2.find(musicID); it != st.q2.end())
	{
		const Queued q = it->second;
		st.q2.erase(it);
		triggerQueuedMusic(q);
	}
	else if (auto q = st.q1.find(musicID); q != st.q1.end())
		q->second.noPrepare = true;
}

// 0x65a30
void GDAudio::stopAndRemoveMusic(int musicID)
{
	auto it = music.find(musicID);
	if (it == music.end()) return;
	if (channels.count(it->second.channelID)) channelStopped(it->second.channelID);
	else music.erase(it);
}

// 0x64b00: the two ids trade their music and their volume / volumeMod / pitch (1 where missing)
void GDAudio::swapMusicIndex(int a, int b)
{
	for (auto* m : {&st.vol[2], &st.volMod[2], &st.pitch[2]})
	{
		m->try_emplace(a, 1.f);
		m->try_emplace(b, 1.f);
		std::swap((*m)[a], (*m)[b]);
	}
	const bool ha = music.count(a), hb = music.count(b);
	if (ha && hb) std::swap(music[a], music[b]);
	else if (ha)
	{
		music[b] = music[a];
		music.erase(a);
	}
	else if (hb)
	{
		music[a] = music[b];
		music.erase(b);
	}
}

// 0x651c0: only ids >= 0 (a prepared song waits at ~channel)
void GDAudio::stopMusicNotInSet(const std::set<int>& keep)
{
	std::vector<int> ids;
	for (const auto& [k, m] : music)
		if (k >= 0 && !keep.count(k)) ids.push_back(k);
	for (int k : ids) stopAndRemoveMusic(k);
}

GDAudio::Channel* GDAudio::musicChannel(int musicID)
{
	auto it = music.find(musicID);
	if (it == music.end()) return nullptr;
	auto c = channels.find(it->second.channelID);
	return c != channels.end() ? &c->second : nullptr;
}

int GDAudio::musicAudioId(int musicID)
{
	Channel* c = musicChannel(musicID);
	return c ? c->audioId : -1;
}

bool GDAudio::isMusicPlaying(int musicID) const   // 0x62930
{
	auto it = music.find(musicID);
	if (it == music.end()) return false;
	auto c = channels.find(it->second.channelID);
	return c != channels.end() && !c->second.paused;
}

bool GDAudio::isMusicPlaying(const std::string& path) const   // 0x62b10
{
	auto it = music.find(0);
	return it != music.end() && it->second.path == path && isMusicPlaying(0);
}

bool GDAudio::isPersistentMatchPlaying(const std::string& path, int musicID) const   // 0x639d0
{
	auto it = music.find(musicID);
	return isMusicPlaying(musicID) && it->second.path == path && it->second.dontReset;
}

int GDAudio::musicKeyOf(int channelID) const
{
	for (const auto& [k, m] : music)
		if (m.channelID == channelID) return k;
	return INT_MIN;
}

void GDAudio::stopChannelNow(int id) { channelStopped(id); }

// 0x61410: neither -> stop; loop -> the current pass is the last; delay -> fade to 0 and stop after it
void GDAudio::stopChannelPtr(int id, bool loop, float delay)
{
	auto it = channels.find(id);
	if (it == channels.end()) return;
	if (!loop && delay <= 0.f) return stopChannelNow(id);
	Channel& c = it->second;
	stoppedChannels.insert(id);
	if (loop)
	{
		c.loop = false;
		if (c.audioId != -1) AudioEngine::setLoop(c.audioId, false);
	}
	if (delay > 0.f)
	{
		const float f = fadeValue(c);
		c.fade = {{c.clock, f}, {c.clock + delay, 0.f}};
		c.stopAt = c.clock + delay;
	}
}

// 0x61010
void GDAudio::stopChannel(int id, int type, bool loop, float delay)
{
	if (type == 0) return stopChannelPtr(id, loop, delay);
	if (type == 2)
	{
		if (auto m = music.find(id); m != music.end()) stopChannelPtr(m->second.channelID, loop, delay);
		return;
	}
	std::vector<int> ids;
	for (const auto& [cid, c] : channels)
		if (!c.music && c.group == id) ids.push_back(cid);
	for (int cid : ids) stopChannelPtr(cid, loop, delay);
}

void GDAudio::setChannelVolume(int id, int type, float v)   // 0x619d0
{
	if (type == 1)
	{
		st.volMod[1].try_emplace(id, 1.f);
		ensureGroup(id);
	}
	st.vol[type][id] = v;
}

void GDAudio::setChannelPitch(int id, int type, float v)   // 0x61d70
{
	if (type == 1) ensureGroup(id);
	st.pitch[type][id] = v;
}

void GDAudio::setChannelVolumeMod(int id, int type, float v)   // 0x61ba0
{
	if (type == 1) ensureGroup(id);
	st.volMod[type][id] = v;
}

// 0x61760: a new tween from the current value (an effect group's volume defaults to 1, every other missing value to 0)
void GDAudio::updateChannel(int id, int type, int mod, float duration, float v)
{
	st.tweens[type].erase({id, mod});
	if (duration <= 0.f)
	{
		if (mod == 0) setChannelVolume(id, type, v);
		else setChannelPitch(id, type, v);
		return;
	}
	float cur;
	if (mod == 0) cur = type == 1 ? st.vol[1].try_emplace(id, 1.f).first->second : st.vol[type][id];
	else cur = st.pitch[type][id];
	Tween t;
	t.duration = duration;
	t.from = cur;
	t.to = v;
	t.value = cur;
	st.tweens[type].emplace(std::make_pair(id, mod), t);
}

// 0x5f370
void GDAudio::updateChannelTweens(float step)
{
	for (int type = 0; type < 3; ++type)
		for (auto it = st.tweens[type].begin(); it != st.tweens[type].end();)
		{
			Tween& t = it->second;
			t.elapsed += step;
			const float k = std::max(0.f, std::fmin(1.f, t.elapsed / t.duration));
			t.value = (t.to - t.from) * k + t.from;
			t.done = k == 1.f;
			const auto [id, mod] = it->first;
			const float value = t.value;
			const bool done = t.done;
			if (mod == 0) setChannelVolume(id, type, value);
			else setChannelPitch(id, type, value);
			if (done) it = st.tweens[type].erase(it);
			else ++it;
		}
}

void GDAudio::stopAllEffects()   // 0x62520
{
	std::vector<int> ids;
	for (const auto& [id, c] : channels)
		if (!c.music) ids.push_back(id);
	for (int id : ids) channelStopped(id);
	for (int t = 0; t < 2; ++t)
	{
		st.vol[t].clear();
		st.volMod[t].clear();
		st.pitch[t].clear();
		st.tweens[t].clear();
	}
	st.intervals.clear();
}

void GDAudio::stopAllMusic(bool clear)   // 0x629a0
{
	std::vector<int> ids;
	for (const auto& [k, m] : music)
		if (clear || !m.dontReset) ids.push_back(m.channelID);
	if (clear)
		for (const auto& [id, c] : channels)
			if (c.music) ids.push_back(id);
	for (int id : ids) channelStopped(id);
	if (clear)
	{
		st.vol[2].clear();
		st.volMod[2].clear();
		st.pitch[2].clear();
	}
}

void GDAudio::clearAllAudio()   // 0x5e0d0
{
	stopAllEffects();
	stopAllMusic(true);
	for (auto& t : st.tweens) t.clear();
	allPaused = false;
}

void GDAudio::pauseAudio()
{
	allPaused = true;
	for (const auto& [k, m] : music)
		if (auto c = channels.find(m.channelID); c != channels.end()) c->second.paused = true;
	for (auto& [id, c] : channels) sync(id, c);
}

void GDAudio::resumeAudio()
{
	allPaused = false;
	for (const auto& [k, m] : music)
		if (k >= 0)
			if (auto c = channels.find(m.channelID); c != channels.end()) c->second.paused = false;
	for (auto& [id, c] : channels) sync(id, c);
}

// resetLevel / destroyPlayer in a platformer: every music without dontReset pauses
void GDAudio::pauseMusicNotDontReset()
{
	for (const auto& [k, m] : music)
		if (!m.dontReset)
			if (auto c = channels.find(m.channelID); c != channels.end())
			{
				c->second.paused = true;
				sync(c->first, c->second);
			}
}

// 0x65360 / 0x654a0: music 0, from the fade it is at (stopAndGetFade)
void GDAudio::fadeInMusic(float seconds)
{
	if (Channel* c = musicChannel(0)) c->fade = {{c->clock, 0.f}, {c->clock + seconds, 1.f}};
}

void GDAudio::fadeOutMusic(float seconds)
{
	if (Channel* c = musicChannel(0))
	{
		const float f = fadeValue(*c);
		c->fade = {{c->clock, f}, {c->clock + seconds, 0.f}};
	}
}

void GDAudio::setMusicLoop(int musicID, bool loop)
{
	if (Channel* c = musicChannel(musicID))
	{
		c->loop = loop;
		if (c->audioId != -1) AudioEngine::setLoop(c->audioId, loop);
	}
}

// 0x5e6d0: every effect channel's sound, position, fades and stop delay, and the whole audio state (no pending queue)
void GDAudio::saveAudioState(State& out)
{
	out = st;
	out.q1.clear();
	out.effects.clear();
	for (const auto& [id, c] : channels)
	{
		if (c.music) continue;
		SavedEffect e;
		e.id = id;
		e.ch = c;
		e.position = c.audioId != -1 ? (double)AudioEngine::getCurrentTime(c.audioId) + c.fileStart : c.pendingPos;
		e.ch.audioId = -1;
		out.effects.push_back(std::move(e));
	}
}

// 0x5eaf0: the saved effects again under their ids, where they were, their fades / delays moved to the new clock
void GDAudio::loadAudioState(const State& in)
{
	for (const SavedEffect& e : in.effects)
	{
		const int id = playEffectAdvanced(e.ch.path, e.ch.speed, e.ch.volume, 0, 0, 0, 0, e.ch.loop, e.ch.effectID, false,
										  e.id, e.ch.uniqueID, 0.f, e.ch.group);
		auto it = channels.find(id);
		if (id <= 0 || id != e.id || it == channels.end()) continue;
		Channel& c = it->second;
		if (c.audioId != -1)
		{
			AudioEngine::stop(c.audioId);
			c.audioId = -1;
		}
		if (e.ch.loop && e.ch.loopPoints) setLoopPoints(c, e.ch.loopStart, e.ch.loopEnd);
		c.pendingPos = e.position;
		const double shift = c.clock - e.ch.clock;
		c.fade = e.ch.fade;
		for (auto& [t, v] : c.fade) t += shift;
		c.stopAt = e.ch.stopAt >= 0.0 ? e.ch.stopAt + shift : -1.0;
		sync(id, c);
	}
	st = in;
	st.effects.clear();
	st.q1.clear();
}

float GDAudio::fadeValue(const Channel& c) const
{
	if (c.fade.empty()) return 1.f;
	const double t = c.clock;
	if (t <= c.fade.front().first) return c.fade.front().second;
	for (size_t i = 1; i < c.fade.size(); ++i)
	{
		const auto& [t1, v1] = c.fade[i];
		if (t <= t1)
		{
			const auto& [t0, v0] = c.fade[i - 1];
			if (t1 <= t0) return v1;
			return (float)(v0 + (v1 - v0) * (t - t0) / (t1 - t0));
		}
	}
	return c.fade.back().second;
}

void GDAudio::createSound(int id, Channel& c)
{
	(void)id;
	ax::AudioPlayerSettings s;
	s.loop = c.loop || c.loopPoints;
	s.volume = 0.f;
	s.time = (float)std::max(0.0, c.pendingPos - c.fileStart);
	c.audioId = AudioEngine::play2d(c.file, s);
	if (c.audioId == AudioEngine::INVALID_AUDIO_ID)
	{
		c.audioId = -1;
		c.stopAt = c.clock;   // nothing to play: the channel ends
		return;
	}
	c.axPaused = false;
	c.lastVol = c.lastPitch = -1.f;
}

// the volume / pitch FMOD would hear: the channel's map values (x its effect group's), its fade, the slider
void GDAudio::sync(int id, Channel& c)
{
	const bool audible = !allPaused && !c.paused;
	if (c.audioId == -1)
	{
		if (!audible || c.stopAt == c.clock) return;
		createSound(id, c);
		if (c.audioId == -1) return;
	}
	if (audible == c.axPaused)
	{
		if (audible) AudioEngine::resume(c.audioId);
		else AudioEngine::pause(c.audioId);
		c.axPaused = !audible;
	}
	float vol, pitch;
	if (c.music)
	{
		const int key = musicKeyOf(id);
		vol = get(st.vol[2], key, 1.f) * get(st.volMod[2], key, 1.f) * (musicGain ? musicGain() : 1.f);
		pitch = get(st.pitch[2], key, 1.f) * (musicPitchMul ? musicPitchMul(key) : 1.f);
	}
	else
	{
		vol = get(st.vol[0], id, 1.f) * get(st.volMod[0], id, 1.f);
		pitch = get(st.pitch[0], id, 1.f);
		if (c.group > 0)
		{
			vol *= get(st.vol[1], c.group, 1.f) * get(st.volMod[1], c.group, 1.f);
			pitch *= get(st.pitch[1], c.group, 1.f);
		}
		vol *= sfxGain ? sfxGain() : 1.f;
	}
	vol *= fadeValue(c);
	pitch = std::max(pitch, 0.01f);   // (OpenAL needs a pitch above 0)
	if (vol != c.lastVol) AudioEngine::setVolume(c.audioId, std::max(vol, 0.f));
	if (pitch != c.lastPitch) AudioEngine::setPitch(c.audioId, pitch);
	c.lastVol = vol;
	c.lastPitch = pitch;
}

void GDAudio::update(float dt)
{
	std::vector<int> ended;
	for (auto& [id, c] : channels)
	{
		if (c.audioId != -1 && AudioEngine::getState(c.audioId) == AudioEngine::AudioState::ERROR)
		{
			c.audioId = -1;
			ended.push_back(id);
			continue;
		}
		if (c.audioId != -1 && !allPaused && !c.paused) c.clock += dt;
		if (c.stopAt >= 0.0 && c.clock >= c.stopAt) ended.push_back(id);
	}
	for (int id : ended) channelStopped(id);
	if (!allPaused)
	{
		st.acc += dt;
		st.elapsed += dt;
		updateQueuedMusic();
		if (st.acc >= 0.016666668f)
		{
			updateChannelTweens(st.acc);
			st.acc = 0.f;
		}
	}
	for (auto& [id, c] : channels) sync(id, c);
}

void GDAudio::stopEverything()
{
	for (auto& [id, c] : channels)
		if (c.audioId != -1) AudioEngine::stop(c.audioId);
	channels.clear();
	effectToChannel.clear();
	stoppedChannels.clear();
	music.clear();
	st = State();
	allPaused = false;
}
