#pragma once
// GD's CCDrawNode (RobTop's libcocos2d) on Axmol's DrawNode, in builds with the Geode loader (OD_GEODE_HOST): the base
// of HardStreak, as in GD. Its functions are the Geode runtime's (geode/runtime/src/cocos/DrawNode.cpp).
//
// RobTop's init draws the node with ShaderPositionColor, not cocos2d 2.2's length-texture shader, so the shapes are the
// plain triangles of cocos2d 2.2's geometry: a dot is a solid square 2 x radius wide, a segment a solid quad 2 x radius
// wide with square caps reaching radius past both ends, a polygon a fan with a border band. Axmol's DrawNode draws
// round, anti-aliased shapes with other widths (a radius-1 segment is a 1-pixel line), so these three (and drawRect,
// which RobTop builds on drawPolygon) are ported; the node's other draw functions are Axmol's.

#include "axmol/2d/DrawNode.h"
#include <cstdint>
#include <vector>

#ifdef OD_GEODE_HOST
namespace cocos2d
{
// RobTop's border placement (drawPolygon). Geode's names; values: 0 a band
// centred on the edges (cocos2d 2.2's), 1 the band from -2 x width to the edge, 2 from the edge to +2 x width,
// along the vertex offsets
enum class BorderAlignment
{
	Outside = 0,
	Center = 1,
	Inside = 2,
};

class CCDrawNode : public ax::DrawNode
{
public:
	static CCDrawNode* create();
	bool init() override;

	bool drawDot(ax::Vec2 const& pos, float radius, ax::Color const& color);
	bool drawSegment(ax::Vec2 const& from, ax::Vec2 const& to, float radius, ax::Color const& color);
	// RobTop's: capTo / capFrom add the square cap at that end (drawSegment: both)
	bool drawSegmentEx(ax::Vec2 const& from, ax::Vec2 const& to, float radius, ax::Color const& color, bool capFrom,
					   bool capTo);
	// drawLines (0x131e0): a capped segment (drawSegmentEx) per pair of points
	bool drawLines(ax::Vec2* points, unsigned int count, float width, ax::Color const& color);
	AX_OD_HOOKABLE bool drawPolygon(ax::Vec2* verts, unsigned int count, ax::Color const& fillColor, float borderWidth,
									ax::Color const& borderColor, BorderAlignment alignment = BorderAlignment::Outside);
	// drawCircle (0x124a0): a regular polygon of `segments` corners from angle 0 through drawPolygon
	bool drawCircle(ax::Vec2 const& center, float radius, ax::Color const& fillColor, float borderWidth,
					ax::Color const& borderColor, unsigned int segments);
	bool drawRect(ax::Vec2 const& from, ax::Vec2 const& to, ax::Color const& fillColor, float borderWidth,
				  ax::Color const& borderColor, BorderAlignment alignment = BorderAlignment::Outside);
	bool drawRect(ax::Rect const& rect, ax::Color const& fillColor, float borderWidth, ax::Color const& borderColor,
				  BorderAlignment alignment = BorderAlignment::Outside);

	// GD's vertex buffer for Geode mods (m_pBuffer: ccV2F_C4B_T2F, m_uBufferCapacity, m_nBufferCount). odGdBuffer()
	// hands out _triangles in that layout, in a malloc'd buffer of m_uBufferCapacity vertices (mods realloc it, as GD
	// does); what was changed in it goes back into _triangles (odGdFlush: before the next hand-out and before the node
	// draws), and vertices written past the end join them when m_nBufferCount grows. The capacity grows as GD's
	// ensureCapacity (0x15180) does: init 512, drawDot 6, drawSegment 18, drawPolygon 9 x count - 6.
	struct OdGdVertex
	{
		ax::Vec2 vertices;
		uint8_t colors[4];
		ax::Vec2 texCoords;
	};
	~CCDrawNode() override;
	void axDraw(ax::Renderer* renderer, const ax::Mat4& transform, uint32_t flags) override;
	OdGdVertex* odGdBuffer();
	void odGdSetBuffer(void* buffer);
	unsigned int odGdCount() const { return static_cast<unsigned int>(_triangles.size()); }
	void odGdSetCount(unsigned int count);
	void odGdFlush();
	// GD's ensureCapacity(count)
	void odGdEnsure(unsigned int count);
	OdGdVertex* _odGdBuffer = nullptr;
	unsigned int _odGdCapacity = 0;
	std::vector<OdGdVertex> _odGdMade;   // the vertices as handed out

#ifdef OD_GEODE  // GD's fields for Geode mods
#	include <Geode/opendash/cocos/DrawNode.inc>
#endif

private:
	// one solid triangle in GD's vertex colour (ccc4BFromccc4F: each channel x 255, truncated)
	void odTriangle(ax::Vec2 const& a, ax::Vec2 const& b, ax::Vec2 const& c, ax::Color const& color);
};
}  // namespace cocos2d
#endif
