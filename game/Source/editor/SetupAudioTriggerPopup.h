// GD 2.2091's SetupAudioTriggerPopup (0x5da530 .. 0x5dbae0): what the SFX, song and edit popups share
#pragma once
#include <utility>
#include <vector>

#include "ButtonSprite.h"
#include "GameToolbox/getTextureString.h"
#include "MenuItemSpriteExtra.h"
#include "TriggerPopupBase.h"
#include "axmol/2d/Sprite.h"

namespace trigpopup
{
	class SetupAudioTriggerPopup : public Popup
	{
	protected:
		// 0x5da530: Start / FadeIn / End / FadeOut (ms) around (centre x, centre y + yOffset); its page argument is unused, they go on page 1
		void addTimeControls(float yOffset)
		{
			const Vec2 c = centre();
			const Vec2 b(c.x, c.y + yOffset);
			vc(0x198, "Start:", b + Vec2(-91.f, -0.f), 0.65f, false, 2, 6, false, 0.f, 1000.f, 1, 0, 1, 2, false);
			vc(0x199, "FadeIn:", b + Vec2(91.f, -0.f), 0.65f, false, 2, 6, false, 0.f, 1000.f, 1, 0, 1, 2, false);
			vc(0x19a, "End:", b + Vec2(-91.f, -39.f), 0.65f, false, 2, 6, false, 0.f, 1000.f, 1, 0, 1, 2, false);
			vc(0x19b, "FadeOut:", b + Vec2(91.f, -39.f), 0.65f, false, 2, 6, false, 0.f, 1000.f, 1, 0, 1, 2, false);
		}
		// 0x5da8f0
		void addProxVolControls(int page)
		{
			const Vec2 c = centre();
			const Vec2 b(c.x, c.y + 42.f);
			createIDNameInput(1, 0x33, "Group ID 1:", c + Vec2(-80.f, 80.f), 0.65f, 6, 0, page, false);
			createIDNameInput(1, 0x47, "Group ID 2:", c + Vec2(80.f, 80.f), 0.65f, 6, 9, page, false);
			vc(0x1a5, "VolNear:", b + Vec2(-91.f, -0.f), 0.65f, false, 1, 6, false, 0.f, 1.f, page, 0, 1, 2, false);
			vc(0x1a8, "MinDist:", b + Vec2(91.f, -0.f), 0.65f, false, 2, 6, false, 0.f, 100.f, page, 0, 1, 0, false);
			vc(0x1a6, "VolMed:", b + Vec2(-91.f, -30.f), 0.65f, false, 1, 6, false, 0.f, 1.f, page, 0, 1, 2, false);
			vc(0x1a9, "Dist2:", b + Vec2(91.f, -30.f), 0.65f, false, 2, 6, false, 0.f, 100.f, page, 0, 1, 0, false);
			vc(0x1a7, "VolFar:", b + Vec2(-91.f, -60.f), 0.65f, false, 1, 6, false, 0.f, 1.f, page, 0, 1, 2, false);
			vc(0x1aa, "Dist3:", b + Vec2(91.f, -60.f), 0.65f, false, 2, 6, false, 0.f, 100.f, page, 0, 1, 0, false);
			createToggleValueControl(0x8a, "P1", b + Vec2(-170.f, -95.f), false, page, 0, 1.f);
			createToggleValueControl(0xc8, "P2", b + Vec2(-110.f, -95.f), false, page, 0, 1.f);
			createToggleValueControl(0x1ac, "Cam", b + Vec2(-50.f, -95.f), false, page, 0, 1.f);
			static const struct { const char* frame; float rotation; } kModes[7] = {
				{"edit_areaModeBtn04_001.png", 0.f}, {"edit_areaModeBtn01_001.png", 0.f}, {"edit_areaModeBtn03_001.png", 180.f}, {"edit_areaModeBtn03_001.png", 0.f},
				{"edit_areaModeBtn01_001.png", 90.f}, {"edit_areaModeBtn03_001.png", 90.f}, {"edit_areaModeBtn03_001.png", -90.f}};
			const int mode = (int)getValue(0x1ca);
			for (int i = 0; i < 7; i++)
			{
				auto* top = Sprite::createWithSpriteFrameName(kModes[i].frame);
				top->setRotation(kModes[i].rotation);
				auto* sprite = ButtonSprite::create(top, 0x20, 0, 32.f, 1.f, true, GameToolbox::getTextureString(i == mode ? "GJ_button_02.png" : "GJ_button_04.png"), true);
				auto* item = MenuItemSpriteExtra::create(sprite, [this](Node* n) { onProxMode(n->getTag()); });
				item->setTag(i);
				pageItems(page).push_back(item);
				_modes.push_back({item, sprite});
				top->setScale(1.8f);
				top->setPosition(Vec2(item->getContentSize().width * 0.5f, item->getContentSize().height * 0.5f));
				item->useGDItemScale();
				item->m_fUnselectedScale = 0.6f;
				item->m_fSelectedScale = 0.6f * item->m_fScaleMult;
				item->setScale(0.6f);
				_buttonMenu->addChild(item);
				item->setPosition(_buttonMenu->convertToNodeSpace(Vec2((float)(i % 4) * 30.0000019f + c.x + 60.f, (float)(i < 4 ? 0 : -30) + (c.y - 54.f))));
			}
			toggleGroup(0x1ac, getValue(0x1ac) != 0.f);
			updateSpecialGroup();
		}
		// 0x5dbae0
		void onValueChanged(int tag, float value) override
		{
			if (tag == 0x8a || tag == 200)
			{
				if (value != 0.f) clearValue(0x1ac);
			}
			else
			{
				if (tag != 0x1ac) return;
				toggleGroup(0x1ac, value != 0.f);
				if (value != 0.f)
				{
					clearValue(0x8a);
					clearValue(200);
				}
			}
			updateSpecialGroup();
		}

	private:
		// 0x5db980
		void onProxMode(int tag)
		{
			updateValue(0x1ca, (float)tag);
			for (auto& [item, sprite] : _modes) sprite->updateBGImage(GameToolbox::getTextureString(item->getTag() == tag ? "GJ_button_02.png" : "GJ_button_04.png"));
		}
		// 0x5dba60
		void updateSpecialGroup() { toggleGroup(9, getValue(0x8a) == 0.f && getValue(200) == 0.f && getValue(0x1ac) == 0.f); }
		std::vector<std::pair<MenuItemSpriteExtra*, ButtonSprite*>> _modes;   // +0x3e8
	};
}
