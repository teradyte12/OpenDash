#include "getTextureString.h"
#include <axmol/platform/FileUtils.h>

// "a.png" -> the file CCFileUtils::fullPathForFilename (libcocos2d 0x70a20) picks: search path by search path, the
// content scale's suffix ("-uhd" at 4, "-hd" at 2, none at 1) down to the plain name, the first that exists
std::string GameToolbox::getTextureString(std::string texture)
{
	return ax::FileUtils::getInstance()->odQualityFilename(texture);
}
