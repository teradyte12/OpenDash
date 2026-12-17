#pragma once
// FMODAudioEngine's channel bookkeeping for the Song / SFX triggers, on axmol's AudioEngine: one channel id counter,
// the effect-channel / effect-group / music (types 0 / 1 / 2) volume, volumeMod and pitch maps with their tweens, the
// music map (music id -> channel), the two queues of triggered music, and the fade points / stop delays FMOD schedules
// on a channel's DSP clock. Not modelled: the pitch-shift DSP (key 405 / 412) and the reverb DSP (407 / 502 / 503:
// only the active preset and its parameter table are kept).
#include <functional>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

class GDAudio
{
public:
	struct Tween   // FMODSoundTween
	{
		float elapsed = 0.f, duration = 0.f, from = 0.f, to = 0.f, value = 0.f;
		bool done = false;
	};
	struct Channel
	{
		int audioId = -1;          // axmol's sound (-1: not created yet)
		bool music = false;
		std::string path;          // the sound file
		std::string file;          // what axmol plays: the path, or its loop-point cut
		double fileStart = 0.0;    // seconds of `path` before `file` begins
		double pendingPos = 0.0;   // seconds into `path` the sound starts from once created
		int effectID = 0, uniqueID = 0, group = 0;
		float speed = 1.f, volume = 1.f;   // as played (FMODSoundState)
		bool loop = false;
		bool loopPoints = false;
		int loopStart = 0, loopEnd = 0;    // ms
		bool paused = false;       // the channel's own setPaused
		bool axPaused = false;     // what axmol was last told
		double clock = 0.0;        // the channel's DSP clock, seconds (runs while it is heard)
		std::vector<std::pair<double, float>> fade;   // addFadePoint (clock, volume)
		double stopAt = -1.0;      // setDelay(.., stopChannels): the clock it stops at
		float lastVol = -1.f, lastPitch = -1.f;
	};
	struct Music   // FMODMusic
	{
		int channelID = 0;
		std::string path;
		bool ogg = false, dontReset = false;
	};
	struct Queued   // FMODQueuedMusic
	{
		std::string path;
		float pitch = 1.f, volume = 1.f;
		int start = 0, end = 0, fadeIn = 0, fadeOut = 0;
		bool loop = false;
		int musicID = 0;
		bool stopMusic = true;
		int channelID = 0;
		bool noPrepare = false;
		int status = 0;
		bool sound = false;
		bool dontReset = false;
	};
	// FMODAudioState: what saveAudioState keeps (the effect channels and every map)
	struct SavedEffect
	{
		int id = 0;
		Channel ch;
		double position = 0.0;   // seconds into the sound
	};
	struct State
	{
		float acc = 0.f, elapsed = 0.f;
		std::map<std::pair<int, int>, Tween> tweens[3];
		std::unordered_map<int, float> vol[3], volMod[3], pitch[3];
		std::unordered_map<int, float> intervals;
		std::map<int, Queued> q1, q2;
		std::vector<SavedEffect> effects;
	};

	// what the sliders give each kind of sound (GameManager m_musicVolume / m_sfxVolume and OpenDash's music gain)
	std::function<float()> musicGain, sfxGain;
	std::function<float(int musicID)> musicPitchMul;   // the editor's music speed on music 0
	int musicOffsetMs = 0;                             // FMODAudioEngine +0x26c m_musicOffset

	std::map<int, Channel> channels;                   // channel id -> channel (channelIDToChannel)
	std::unordered_map<int, int> effectToChannel;      // effectIDToChannelID
	std::set<int> stoppedChannels;                     // m_stoppedChannels
	std::map<int, Music> music;                        // m_fmodMusic
	State st;                                          // m_audioState
	bool allPaused = false;                            // m_allAudioPaused

	static double soundLengthMs(const std::string& path);   // Sound::getLength(MS)

	// the 12 FMOD SFX-reverb DSP parameters (FMOD_DSP_SFXREVERB order) updateReverb sets
	struct ReverbParams
	{
		float decayTime, earlyDelay, lateDelay, hfReference, hfDecayRatio, diffusion, density, lowShelfFrequency,
			lowShelfGain, highCut, earlyLateMix, wetLevel;
	};
	static constexpr int kReverbPresets = 23;
	static std::string reverbToString(int preset);         // 0x5da00 ("NA" outside 0..22)
	static const ReverbParams& reverbParams(int preset);   // 0x5d140's table (outside 0..22: GENERIC's)
	int reverbPreset = 0;                                  // +0x6e8 m_reverbPreset
	// 0x5d140: a new preset (or force) goes onto the reverb channel's DSP; only the preset is kept here
	void updateReverb(int preset, bool force);

	// 0x606d0 / the channel end callback
	int registerChannel(Channel&& c, int channelID, int effectID);
	void channelStopped(int id);
	int channelIDForUniqueID(int effectID) const;

	// 0x5faf0
	int playEffectAdvanced(const std::string& path, float speed, float volume, int start, int end, int fadeIn, int fadeOut,
						   bool loop, int effectID, bool override, int channelID, int uniqueID, float minInterval, int group);
	void loadMusic(const std::string& path, float speed, float volume, bool loop, int musicID, bool dontReset);
	void setMusicTimeMS(int ms, int musicID, int extraMs = 0);
	void startMusic(int start, int end, int fadeIn, int fadeOut, bool loop, int musicID, bool noResume);
	void queueStartMusic(const std::string& path, float pitch, float volume, bool loop, int start, int end, int fadeIn,
						 int fadeOut, int musicID, int channelID, bool noPrepare, bool dontReset);
	void updateQueuedMusic();
	void triggerQueuedMusic(Queued q);
	void activateQueuedMusic(int musicID);
	void stopAndRemoveMusic(int musicID);
	void swapMusicIndex(int a, int b);
	void stopMusicNotInSet(const std::set<int>& keep);
	bool isMusicPlaying(int musicID) const;
	bool isMusicPlaying(const std::string& path) const;   // 0x62b10: music 0 plays that file
	bool isPersistentMatchPlaying(const std::string& path, int musicID) const;
	Channel* musicChannel(int musicID);
	int musicAudioId(int musicID);

	void stopChannel(int id, int type, bool loop, float delay);
	void setChannelVolume(int id, int type, float v);
	void setChannelPitch(int id, int type, float v);
	void setChannelVolumeMod(int id, int type, float v);
	void updateChannel(int id, int type, int mod, float duration, float v);

	void stopAllEffects();
	void stopAllMusic(bool clear);
	void clearAllAudio();
	void pauseAudio();     // GJBaseGameLayer::pauseAudio 0x340330
	void resumeAudio();    // GJBaseGameLayer::resumeAudio 0x340480 (+ resumeAllMusic 0x62ab0)
	void pauseMusicNotDontReset();
	void fadeInMusic(float seconds);
	void fadeOutMusic(float seconds);
	void setMusicLoop(int musicID, bool loop);

	void saveAudioState(State& out);
	void loadAudioState(const State& in);

	// FMODAudioEngine::update 0x5e180 (+ the per-frame channel upkeep axmol needs)
	void update(float dt);
	void stopEverything();   // (the layer goes away)

private:
	void stopChannelNow(int id);
	void stopChannelPtr(int id, bool loop, float delay);
	void createSound(int id, Channel& c);
	void sync(int id, Channel& c);
	float fadeValue(const Channel& c) const;
	void setLoopPoints(Channel& c, int startMs, int endMs);
	void setPosition(Channel& c, double sec);
	bool preloadMusic(const std::string& path, int musicID);
	void ensureGroup(int group);
	int musicKeyOf(int channelID) const;
	void updateChannelTweens(float step);
};
