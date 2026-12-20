// SPDX-License-Identifier: GPL-3.0-or-later
// The client's light feed: DayNight::LoadLightingBands answered from the retail tables for the retail sets, the retail zone
// light polygons added to the client's near lights after DayNight::FindAndAddZoneLight, and a note of the client's own
// light rows before the retail ones are joined; and a map named by LockedLights lit by its one Light everywhere (the map's
// lights narrowed after DayNight::LightLoad, the light state at the camera taken from that Light's set). Everything else is
// the client's.

#pragma once

#include "LightSettings.hpp"

#include <wxl/Intercept.hpp>
#include <wxl/abi/Light.h>

#include <cstdint>

namespace scene::light
{
    class Feed
    {
    public:
        /// Follows the client's functions. `settings` outlives the feed and is read at each call. A function that
        /// cannot be followed is logged and left to the client.
        void Start(const LightSettings* settings);

    private:
        wxl::Interception m_ownRows;
        wxl::Interception m_bands;
        wxl::Interception m_zones;
        wxl::Interception m_ownZones;
        wxl::Interception m_load;
    };

    /// The light state at the camera: wxl.light's Current. On a map locked to one Light, Current is that Light's clear set
    /// once the lock is handed to wxl.light (version 2, SetMapLock); with an older wxl.light, or a lock it refused, this
    /// extension answers that set itself at the time of day Current would take, whatever the place. False: no state.
    bool CameraLight(WXL_LightState& out);

    /// Whether a retail set was served from the retail tables in the last second (the client's lighting runs each frame),
    /// and the last one's id (retail's, 1:1): the world is lit by the retail tables.
    bool RetailServed(uint32_t* retailParamsId = nullptr);
}
