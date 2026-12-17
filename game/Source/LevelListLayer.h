#pragma once

#include <memory>

namespace ax
{
	class Scene;
}
struct GJLevelList;

// GD LevelListLayer (scene 0x42b070, init 0x42b2b0): a LevelBrowserLayer with the list's own page; see
// LevelBrowserLayer::createForList.
namespace LevelListLayer
{
	ax::Scene* scene(const std::shared_ptr<GJLevelList>& list);
}
