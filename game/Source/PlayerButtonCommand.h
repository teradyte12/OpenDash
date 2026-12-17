#pragma once

#include "GameToolbox/enums.h"

// GJBaseGameLayer::m_queuedButtons entry (GD 2.2091): one queued press / release, with the step and time it is due
struct PlayerButtonCommand
{
	PlayerButton m_button = PlayerButton::Jump;
	bool m_isPush = false;
	bool m_isPlayer2 = false;
	int m_step = 0;
	double m_timestamp = 0.0;

#ifdef OD_GEODE  // GD API for Geode mods
#    include <Geode/opendash/mixin/PlayerButtonCommand.inc>
#endif
};
