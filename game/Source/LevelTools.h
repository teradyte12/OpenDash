#pragma once

#include <string>
#include <string_view>

#include "axmol/platform/PlatformMacros.h"

class GJGameLevel;

namespace LevelTools {
	OD_HOOKABLE bool verifyLevelIntegrity(std::string levelData, int id);   // 0x467e80
	
	std::string getAudioFilename(int lid);
	OD_HOOKABLE std::string getAudioTitle(int lid);
	int getArtistForAudio(int lid);
	std::string getNameForArtist(int artistId);
	std::string getFbURLForArtist(int artistId);
	std::string getNgURLForArtist(int artistId);
	std::string getYtURLForArtist(int artistId);
	std::string getURLForAudio(int lid);

	// LevelTools::getLevel (:120696): a new main / tower level object (caller owns it)
	GJGameLevel* getLevel(int levelID, bool dontGetLevelString);
}
