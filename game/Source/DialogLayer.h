#pragma once

#include <string>
#include <string_view>

#include "axmol/2d/Layer.h"
#include "axmol/base/Vector.h"
#include "GDArrayRef.h"
#include "TextArea.h"

namespace ax
{
	class Label;
	class Sprite;
	class PointerEventListener;
	class KeyboardEventListener;
}

// GD 2.2091 DialogObject (DialogObject::create 0x174920, 0x88 bytes): one line of a DialogLayer.
class DialogObject : public ax::Object
{
public:
	// DialogObject::create(character, text, characterFrame, textScale, unskippable, nameColor)
	static DialogObject* create(std::string_view character, std::string_view text, int characterFrame = 0,
								float textScale = 1.f, bool unskippable = false,
								ax::Color32 nameColor = ax::Color32(255, 255, 255, 255));
	// DialogObject::init (inline in create 0x174920): stores the arguments
	bool init(std::string character, std::string text, int characterFrame, float textScale, bool unskippable,
			  ax::Color32 nameColor);

	std::string _text;          // +0x38
	std::string _character;     // +0x58
	int _characterFrame = 0;    // +0x78 (dialogIcon_%03d.png, at most 56; 0 = no portrait)
	ax::Color32 _nameColor;     // +0x7c (ccColor3B)
	float _textScale = 1.f;     // +0x80
	bool _unskippable = false;  // +0x84 (a tap cannot cut its typewriter short)

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/DialogObject.inc>
#endif
};

class DialogLayer;

// GD DialogDelegate: DialogLayer::onClose calls m_delegate->dialogClosed(this)
class DialogDelegate
{
public:
	virtual ~DialogDelegate() = default;
	virtual void dialogClosed(DialogLayer*) {}

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/DialogDelegate.inc>
#endif
};

// GD 2.2091 DialogLayer (0x174ae0): the character dialog box over a 150-alpha black layer (touch priority -501,
// swallowed). A tap skips the typewriter, then shows the next object, then closes.
class DialogLayer : public ax::LayerColor, public TextAreaDelegate
{
public:
	// DialogLayer::createDialogLayer(object, objects, background): `objects` (when not empty) is shown one by one
	// instead of `object`
	static DialogLayer* createDialogLayer(DialogObject* object, const ax::Vector<DialogObject*>& objects, int background);
	static DialogLayer* create(DialogObject* object, int background)
	{
		return createDialogLayer(object, {}, background);
	}

	// (hookable by Geode mods: displayNextObject 0x1750b0, displayDialogObject 0x175110, updateNavButtonFrame 0x175460,
	// handleDialogTap 0x1754e0, addToMainScene 0x175660, onClose 0x1756d0, animateIn 0x175a20)
	OD_HOOKABLE void displayNextObject();
	OD_HOOKABLE void displayDialogObject(DialogObject* object);
	OD_HOOKABLE void updateNavButtonFrame();
	OD_HOOKABLE void handleDialogTap();
	// DialogLayer::addToMainScene: the running scene, z max(1000, highest + 1)
	OD_HOOKABLE void addToMainScene();
	OD_HOOKABLE void onClose();
	void keyBackClicked() override { onClose(); }
	void fadeInTextFinished(TextArea*) override;
	// DialogLayer::animateInRandomSide (0x175830)
	void animateInRandomSide();
	// GD's unnamed 0x175a20: 1 scale in, 2 from the left, 3 from the right, 4 from the top, 5 in place
	OD_HOOKABLE void animateIn(int type);

	ax::Layer* getMainLayer() const { return _mainLayer; }

	DialogDelegate* _delegate = nullptr;   // +0x270
	bool _handleTap = false;               // +0x278 (taps go through during the 0.2 s after animating in)
	bool _noRemove = false;                // onClose keeps the layer

private:
	bool init(DialogObject* object, const ax::Vector<DialogObject*>& objects, int background);

	double _animateTime = 0.0;             // +0x228 (_ftime64 seconds, millisecond resolution)
	ax::Layer* _mainLayer = nullptr;       // +0x230
	ax::Label* _characterLabel = nullptr;  // +0x238
	TextArea* _textArea = nullptr;         // +0x240
	ax::Sprite* _characterSprite = nullptr;// +0x248
	ax::Vector<DialogObject*> _objects;    // +0x250
	bool _hasObjects = false;              // (+0x250 != null)
	ax::Sprite* _navSprite = nullptr;      // +0x260
	bool _animating = false;               // +0x268
	bool _unskippable = false;             // +0x269
	intptr_t _touchID = -1;                // CCTouchDelegate +0x118
	ax::PointerEventListener* _touchListener = nullptr;
	ax::KeyboardEventListener* _keyListener = nullptr;

	GDArrayRef _gdDialogObjects;   // the GD API's m_dialogObjects: _objects + what mods add

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/DialogLayer.inc>
#endif
};
