#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "axmol/base/Types.h"
#include "TextArea.h"

namespace ax
{
	class Label;
	class Node;
}
struct EmoteInfo;

// GD comment/message emotes: MultilineBitmapFont::initWithFont (@0x78cb0) + stringWithMaxWidth (@0x7aca0), with ":name:"
// emote codes (FUN_14007f840) as inline EmoteSprites sized to the line height; emote codes wrap as one unit. The text
// itself is a TextArea created with maxEmoji (TextArea::layoutEmotes, EmoteText.cpp); these are the shared helpers.
struct EmoteSegment
{
	enum class Kind { Text, Emote };
	Kind kind = Kind::Text;
	std::string text;     // Text: the characters; Emote: the name between the colons (no colons)
	int line = 0;         // wrapped line index
};

class EmoteText
{
public:
	// FUN_14007fc10: code points, with each of the first maxCount emotes counted as one
	static int visibleLength(std::string_view text, int maxCount);
	static std::vector<EmoteSegment> layoutSegments(std::string_view text, const std::string& font, float scale,
													float width);
	// One-line CCLabelBMFont with emotes (2.209 NewsPopup title): the first maxCount ":name:" codes become placeholder
	// glyphs, then FUN_14007ffd0 puts an EmoteSprite on each (added to `parent` at the label's z + 1).
	static std::string labelString(std::string_view text, int maxCount, std::vector<const EmoteInfo*>& emotes);
	static void addLabelEmotes(ax::Label* label, ax::Node* parent, const std::vector<const EmoteInfo*>& emotes);
};
