#include "CCSpriteGrayscale.h"

#include "axmol/platform/FileUtils.h"
#include "axmol/renderer/ProgramManager.h"

namespace CCSpriteGrayscale
{
	// CCSpriteGrayscale::createWithSpriteFrameName (0x4d150)
	ax::Sprite* createWithSpriteFrameName(const std::string& frame)
	{
		auto s = ax::Sprite::createWithSpriteFrameName(frame);
		if (!s) return nullptr;
		// (a build configured before gd_grayscale.frag existed has no compiled shader: the sprite stays in colour)
		static const bool have = ax::FileUtils::getInstance()->isFileExist(
			ax::FileUtils::getInstance()->fullPathForFilename("custom/gd_grayscale_fs"));
		auto* prog = have ? axpm->loadProgram("positionTextureColor_vs", "custom/gd_grayscale_fs", ax::rhi::VertexLayoutKind::Sprite) : nullptr;
		if (!prog) return s;
		s->setProgramState(new ax::rhi::ProgramState(prog), true);
		setLuminance(s, 0.21f, 0.72f, 0.07f);
		return s;
	}
}
