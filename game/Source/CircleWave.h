#pragma once
#include <cstddef>
#include <cstdlib>
#include <string_view>

#include "axmol/2d/DrawNode.h"
#include "axmol/2d/ActionTween.h"
#include "axmol/platform/PlatformMacros.h"
#include <vector>
#include "axmol/2d/Sprite.h"
#include "axmol/2d/ParticleSystem.h"
#include "axmol/2d/RenderTexture.h"

namespace ax 
{
	class Renderer;
	class Mat4;
	class Node;
}

class CircleWave;
// GD's CCCircleWaveDelegate: told before a wave removes itself (CCCircleWave::removeMeAndCleanup 0x46c10)
class CircleWaveDelegate {
public:
	virtual void circleWaveWillBeRemoved(CircleWave* circleWave) {}

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/CCCircleWaveDelegate.inc>
#endif
};

// PlayLayer +0x3a68 m_circleWaveArray: a CCArray that retains its waves. Laid out as cocos2d 2.2's ccArray {num, max,
// arr} (malloc'd) so the GD API's CCArray shares this storage.
struct CircleWaveArray
{
	unsigned int num = 0;
	unsigned int max = 0;
	ax::Object** arr = nullptr;
	// the GD API's CCArray over this storage (Geode builds): detachView gives it storage of its own and releases it
	ax::Object* gdView = nullptr;
	inline static void (*detachView)(ax::Object* view) = nullptr;

	CircleWaveArray() = default;
	CircleWaveArray(const CircleWaveArray&) = delete;
	CircleWaveArray& operator=(const CircleWaveArray&) = delete;
	~CircleWaveArray()
	{
		clear();
		if (gdView && detachView) detachView(gdView);
		std::free(arr);
	}

	// CCArray::addObject: retains
	void add(ax::Object* o)
	{
		if (num + 1 > max)
		{
			const unsigned int newMax = max ? max * 2 : 1u;
			arr = static_cast<ax::Object**>(std::realloc(arr, newMax * sizeof(ax::Object*)));
			max = newMax;
		}
		o->retain();
		arr[num++] = o;
	}
	// CCArray::removeObject(o, true): the first match leaves and is released
	void remove(ax::Object* o)
	{
		for (unsigned int i = 0; i < num; i++)
			if (arr[i] == o)
			{
				for (unsigned int j = i + 1; j < num; j++) arr[j - 1] = arr[j];
				num--;
				o->release();
				return;
			}
	}
	// CCArray::removeAllObjects
	void clear()
	{
		while (num) arr[--num]->release();
	}
};
static_assert(offsetof(CircleWaveArray, num) == 0 && offsetof(CircleWaveArray, max) == sizeof(unsigned int) &&
			  offsetof(CircleWaveArray, arr) == 2 * sizeof(unsigned int));

// PlayLayer::circleWaveWillBeRemoved (0x513870): the layer's array lets go of the wave
struct CircleWaveArrayDelegate : CircleWaveDelegate
{
	CircleWaveArray* array = nullptr;
	explicit CircleWaveArrayDelegate(CircleWaveArray* a) : array(a) {}
	void circleWaveWillBeRemoved(CircleWave* circleWave) override;
};

// GD's CCCircleWave (2.2091 0x464d0..0x46c10): a disc or ring whose radius and opacity are tweened by the director's
// action manager, drawn additive; it removes itself when the tweens end. The DrawNode geometry is rebuilt in update().
class CircleWave : public ax::DrawNode, public ax::ActionTweenDelegate {
	friend class VisualCapture;   // capture state dumps
public:
	// GD create(startRadius, endRadius, duration, fadeIn, easeOut) plus what its callers set next: m_color (rgb of
	// `color`, its alpha becomes m_opacityMod), m_circleMode (outline unless `filled`) and m_lineWidth
	static CircleWave* create(float duration, ax::Color32 color, float startRadius, float endRadius, bool fadeIn, bool filled,
							  float lineWidth = 2.0f, bool easeOut = true);
	~CircleWave() override { AX_SAFE_RELEASE(_followedNode); }

	// followObject(target, false): the wave sits on the target every frame (updatePosition) and at every tween step
	void followNode(ax::Node* node);
	// updatePosition (0x46800); the capture calls it before dumping
	void syncFollow() { if (_followedNode) setPosition(_followedNode->getPosition()); }

	float _opacityMod = 1.f;   // m_opacityMod: scales the drawn opacity, m_opacity tweens unscaled
	CircleWaveDelegate* _delegate = nullptr;   // m_delegate

	// CCCircleWave::init (0x46580)
	OD_HOOKABLE bool init(float startRadius, float endRadius, float duration, bool fadeIn, bool easeOut);
#ifdef OD_GEODE_HOST
	// CCCircleWave::draw (0x46ae0): the circle at m_position, built when drawn
	OD_HOOKABLE void draw() override;
	// CCCircleWave::setPosition (0x467c0): the node stays at the origin, the circle goes to m_position
	OD_HOOKABLE void setPosition(const ax::Vec2& position) override;
	// (cocos2d 2.2's CCNode routes these through setPosition)
	void setPosition(float x, float y) override { setPosition(ax::Vec2(x, y)); }
	void setPositionX(float x) override { setPosition(ax::Vec2(x, _circlePos.y)); }
	void setPositionY(float y) override { setPosition(ax::Vec2(_circlePos.x, y)); }
#endif
	ax::Vec2 _circlePos;   // m_position: where the circle is drawn in the node's space (stays zero outside the Geode host)

private:
	void updateTweenAction(float value, std::string_view key) override;   // 0x46840
	// do NOT override DrawNode::draw() outside the Geode host: the base one submits the geometry update() builds
	void update(float dt) override;
	void buildCircle();
	// CCCircleWave::removeMeAndCleanup (0x46c10): the delegate is told, then the wave leaves its parent
	void removeMeAndCleanup();

	ax::Color32 _color{255, 255, 255, 255};   // m_color (rgb)
	float _radius = 0.f;                       // m_radius
	float _opacity = 255.f;                    // m_opacity, 0..255
	bool _filled = true;                       // m_circleMode 0 (filled) / 1 (outline)
	float _lineWidth = 2.f;                    // m_lineWidth: the outline's glLineWidth, framebuffer pixels
	ax::Node* _followedNode = nullptr;         // m_target

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/CCCircleWave.inc>
#endif
};
// GD's cocos2d::CCLightning (:34051): a midpoint-displacement bolt from the node to `strike`
// (relative), fixed LCG seed, additive lines `width` FRAMEBUFFER pixels wide, Show -> FadeOut(duration) -> removed.
class Lightning : public ax::DrawNode {
public:
	static Lightning* create(ax::Vec2 strike, ax::Color32 color, float width, float duration, int displacement = 160);
	// CCLightning +0x17c m_opacity (2.2081 lightningFlash's last argument): the bolt's alpha before the fade
	void setLightningOpacity(float opacity) { _opacity = opacity; update(0.f); }
private:
	bool init(ax::Vec2 strike, ax::Color32 color, float width, float duration, int displacement);
	void update(float dt) override;
	std::vector<ax::Vec2> _verts;
	ax::Color32 _color;
	float _width = 2.f, _duration = 0.5f, _elapsed = 0.f;
	float _opacity = 1.f;
};

// GD ExplodeItemNode (2.2081 createSprites 0x3845b0): the death shatter. The icon is rendered into a texture and cut
// into countX x countY pieces that fly, spin, bounce off y = 90 and fade over the last 0.5 s of a 1.4 s life.
class ExplodeItemNode : public ax::Node {
public:
	static ExplodeItemNode* create(ax::Texture2D* tex, bool texFlippedY);
	// ExplodeItemNode::create(CCRenderTexture*) (0x4e2910): the render texture's picture
	static ExplodeItemNode* create(ax::RenderTexture* texture);
	void createSprites(int countX, int countY, float xVel, float xVar, float yVel, float yVar, float life,
					   float lifeVar, ax::Color startColor, ax::Color endColor, bool noParticles);
	void update(float dt) override;
private:
	struct Piece { ax::Sprite* spr; float vx, vy, life, fade, spin; ax::ParticleSystem* trail; };
	std::vector<Piece> _pieces;
	ax::Texture2D* _tex = nullptr;
	bool _texFlippedY = true;
	float _floorHeight = 90.f;   // m_floorHeight (init: 90)
	bool _noGravity = false;

};

// GD CCLightStrip (:60504-60900): additive trapezoid growing along +y after `delay`: height 1 -> `height`, width
// startW -> endW over `duration` (EaseOut 2); bottom width startW + (w - startW) * 0.25, top width w, alpha = opacity / 255.
class LightStrip : public ax::DrawNode, public ax::ActionTweenDelegate {
public:
	static LightStrip* create(float startW, float endW, float height, float duration, float delay);
	void updateTweenAction(float value, std::string_view key) override;
	void update(float dt) override;
	ax::Color32 _color{255, 255, 255, 255};
	float _opacity = 255.f;
private:
	float _startW = 0.f, _endW = 0.f, _w = 0.f, _h = 1.f;
};

// GD CCLightFlash::playEffect (:60904-61010): `count` strips at `pos` spread over [rot - rotVar, rot + rotVar] (random remaining slot
// + random fraction), delay base + i*step +- delayVar; `fadeDelay` after the last strip, fadeAndRemove: Delay(r*0.2) + opacity tween 0.5 +- 0.1.
class LightFlash : public ax::Node {
public:
	static LightFlash* create();
	// CCLightFlash::playEffect (0x470c0); circleRotation and fadeIn are unused there
	OD_HOOKABLE void playEffect(ax::Vec2 pos, ax::Color32 color, float startW, float startWVar, float endW, float endWVar,
								float height, float dur, float durVar, float delayStep, float delayBase, float delayVar,
								float rot, float rotVar, float op, float opVar, int count, bool circleRotation, bool fadeIn,
								float fadeDelay);
private:
	std::vector<LightStrip*> _strips;


#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/CCLightFlash.inc>
#endif
};
