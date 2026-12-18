#include "CCSpriteGrayscale.h"

#include "axmol/platform/FileUtils.h"
#include "axmol/renderer/ProgramManager.h"

namespace CCSpriteGrayscale
{
	// the grayscale program on a new sprite
	static ax::Sprite* grey(ax::Sprite* s)
	{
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

	// CCSpriteGrayscale::createWithSpriteFrameName (0x4d150)
	ax::Sprite* createWithSpriteFrameName(const std::string& frame) { return grey(ax::Sprite::createWithSpriteFrameName(frame)); }
	ax::Sprite* createWithTexture(ax::Texture2D* texture) { return texture ? grey(ax::Sprite::createWithTexture(texture)) : nullptr; }
	ax::Sprite* createWithSpriteFrame(ax::SpriteFrame* frame) { return frame ? grey(ax::Sprite::createWithSpriteFrame(frame)) : nullptr; }
	ax::Sprite* create(const std::string& file) { return grey(ax::Sprite::create(file)); }
}
