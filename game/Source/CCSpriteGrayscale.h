#pragma once
// GD 2.2091 CCSpriteGrayscale (createWithSpriteFrameName 0x4d150): a sprite drawn with shaders/gd_grayscale.frag, which
// greys the tinted texel with per-sprite luminance weights (default 0.21, 0.72, 0.07); setLuminance writes them.
#include <string>

#include "axmol/2d/Sprite.h"
#include "axmol/rhi/ProgramState.h"

namespace CCSpriteGrayscale
{
	inline void setLuminance(ax::Sprite* s, float r, float g, float b)
	{
		auto* ps = s ? s->getProgramState() : nullptr;
		if (!ps) return;
		const auto loc = ps->getUniformLocation("u_lum");
		if (!loc) return;
		const float lum[4] = {r, g, b, 0.f};
		ps->setUniform(loc, lum, sizeof(lum));
	}

	OD_HOOKABLE ax::Sprite* createWithSpriteFrameName(const std::string& frame);   // 0x4d150
	// GD's inline creators (initWithTexture / initWithSpriteFrame + CCSpriteWithHue::initShader)
	ax::Sprite* createWithTexture(ax::Texture2D* texture);
	ax::Sprite* createWithSpriteFrame(ax::SpriteFrame* frame);
	ax::Sprite* create(const std::string& file);
}
