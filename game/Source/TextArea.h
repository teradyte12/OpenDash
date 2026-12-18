#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "axmol/2d/Sprite.h"

namespace ax
{
	class Label;
	class Node;
	class Sprite;
}

class TextArea;
class EmoteSprite;

// GD TextAreaDelegate: TextArea::fadeInCharacters ends with a CCCallFunc (2.2091 0x8a830) that sets m_allShown and
// calls m_delegate->fadeInTextFinished(this)
class TextAreaDelegate
{
public:
	virtual ~TextAreaDelegate() = default;
	virtual void fadeInTextFinished(TextArea*) {}
};

// GD TextArea + MultilineBitmapFont (:51788-51945, 47831-48600): wrapped BMFont lines with GD's colour tags
// (readColorInfo :48100). Content size (width, (lines-1) * lineHeight); line i at y = height - i * lineHeight, x = width * anchor.x.
// GD's TextArea is a CCSprite with no texture of its own
class TextArea : public ax::Sprite
{
public:
	static TextArea* create(std::string_view text, std::string_view font, float scale, float width, ax::Vec2 anchor,
							float lineHeight, bool disableColor = false);
	// TextArea::create (2.2091 0x89e30) with m_maxEmoji (+0x25c): laid out like MultilineBitmapFont::initWithFont (0x78e20)
	// + stringWithMaxWidth (0x7aca0), the first maxEmoji ":name:" codes drawn as EmoteSprites (EmoteText.cpp).
	// Content (width, lines * lineHeight), each line from the top by its label anchor.
	static TextArea* create(std::string_view text, std::string_view font, float scale, float width, ax::Vec2 anchor,
							float lineHeight, bool disableColor, int maxEmoji);
	void setString(std::string_view text);
	const std::string& getString() const { return _text; }
	const std::vector<ax::Label*>& getLines() const { return _lines; }
	int getLineCount() const { return (int)_lines.size(); }
	// TextArea::setOpacity (2.2091 0x8a850, MultilineBitmapFont::setOpacity 0x79b00): the node's own opacity, its text's
	// and its emotes'
	void setOpacity(uint8_t opacity) override;
	// GD m_maxWidth (MultilineBitmapFont +1748, :48444): the widest line, content width x scale
	float getMaxWidth() const { return _maxWidth; }
	// TextArea::colorAllCharactersTo (2.2091 0x8a890): every glyph of every line, and every emote, to one colour
	void colorAllCharactersTo(ax::Color32 color);
	// GD m_rectHeight: (lines - 1) * (int)lineHeight
	int rectHeight() const { return ((int)_lines.size() - 1) * (int)_lineHeight; }
	// 2.2091 0x8a4f0: sets `text` wrapped to `width` at scale 1, then shrinks the node (wrap width / scale) until
	// (rectHeight + lineHeight + extra) * scale fits maxHeight, never below minScale, and grows it back by 0.05 while it fits
	void fitText(std::string_view text, float width, float maxHeight, float minScale, float extra);
	// text with the colour tags removed
	static std::string stripTags(std::string_view text);
	// readColorInfo as a public helper (2.209 MultilineBitmapFont::readColorInfo): the text without the tags, and the
	// colour runs as inclusive indices into that text
	struct ColorRun
	{
		int start, end;
		ax::Color32 color;
	};
	static std::string parseColorTags(std::string_view text, std::vector<ColorRun>* runs);

	// m_disableColor (+0x258): the colour tags are shown as typed. Each setter below lays the text out again.
	void setDisableColor(bool disable);
	// m_width (+0x270), the wrap width
	void setWidth(float width);
	float getWidth() const { return _width; }
	float getLineHeight() const { return _lineHeight; }

	// The emote layout (the create with maxEmoji):
	// m_maxEmoji (+0x25c): how many ":name:" codes become emotes
	void setEmoteLimit(int limit);
	int getEmoteLimit() const { return _emoteLimit; }
	// +0x260 (MultilineBitmapFont +0x268, the "jumbo" fit ratio). 0 = off; emotes-only messages set the jumbo value
	void setJumbo(float jumbo);
	float getJumbo() const { return _jumbo; }
	// extra colour runs as inclusive byte indices into the RAW string (the chat link colouring of FUN_1400e3880)
	void setRawColorRuns(const std::vector<ColorRun>& runs);
	// GD 2.2091 TextArea::setString (0x8a090) node geometry (CCTextInputNode::addTextArea's field uses it): content
	// ((int)(width * csf), (lines - 1) * (int)lineHeight), the lines in an inner node
	void setGDTextAreaLayout(bool on);
	// the content height of that layout
	int gdHeight() const { return _gdHeight; }
	// Emote sprites created for the current string, in order.
	const std::vector<EmoteSprite*>& getEmotes() const { return _emotes; }
	// MultilineBitmapFont +0x270: the node holding the emotes (null without emotes)
	ax::Node* getEmoteNode() const { return _emoteNode; }

	// TextArea::fadeInCharacters (2.2091 0x8ab40): the typewriter (spaces included), with <dNNN> delays, <iNNN> groups
	// and <sAFF> shakes. Returns the time until the last one is in.
	float fadeInCharacters(float fadeTime, float charDelay, bool fadeOut = false, int animation = 0);
	// TextArea::stopAllCharacterActions (2.2091 0x8a770)
	void stopAllCharacterActions();
	// TextArea::update (2.2091 0x8a940): the <s> shake
	void update(float dt) override;

	TextAreaDelegate* _delegate = nullptr;   // m_delegate (+0x2c8)
	bool _allShown = false;                  // m_allShown (+0x2a8)

private:
	// the per-character fields GD keeps on its font sprites (+0x260..+0x27c), for each character of GD's line
	// string; `sprite` is null where Axmol makes no letter (spaces, the newline, trailing spaces)
	struct CharFx
	{
		ax::Sprite* sprite = nullptr;
		bool instant = false;        // +0x260 (<i>)
		float instantTime = 0.f;     // +0x264
		float delay = 0.f;           // +0x268 (<d>)
		float shakeInterval = 0.f;   // +0x26c (<s>: 1 / the two-digit frequency)
		float shakeStrength = 0.f;   // +0x270 (<s>: the one-digit strength)
		float nextShake = 0.f;       // +0x274
		int shakeGroup = 0;          // +0x278
		ax::Vec2 origin;             // +0x27c
	};
	std::vector<std::vector<CharFx>> _chars;
	// m_shakeCharacters (CCDictionary group -> CCArray, in insertion order): (line, index) of each member
	std::vector<std::pair<int, std::vector<std::pair<int, int>>>> _shakeGroups;
	float _shakeElapsed = 0.f;   // m_shakeElapsed

private:
	bool init(std::string_view text, std::string_view font, float scale, float width, ax::Vec2 anchor, float lineHeight,
			  bool disableColor, bool emoteLayout, int maxEmoji);
	// the emote layout's setString (EmoteText.cpp)
	void layoutEmotes();

	std::string _text;
	std::string _font;
	float _scale = 1.f;
	float _width = 0.f;
	float _lineHeight = 20.f;
	ax::Vec2 _anchor{0.5f, 0.5f};
	bool _disableColor = false;
	std::vector<ax::Label*> _lines;
	float _maxWidth = 0.f;

	bool _emoteLayout = false;
	int _emoteLimit = 0;
	float _jumbo = 0.f;
	std::vector<ColorRun> _rawRuns;
	std::vector<EmoteSprite*> _emotes;
	ax::Node* _emoteNode = nullptr;   // MultilineBitmapFont+0x270 emote container (z 10)
	ax::Node* _emoteHost = nullptr;   // the inner node of the GD layout
	bool _gdLayout = false;
	int _gdHeight = 0;

	friend class AchievementBar;   // (sets GD's m_height after creating it)
	friend class LevelLeaderboard;


#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/TextArea.inc>
#endif
};
