// SPDX-License-Identifier: GPL-3.0-or-later
// What the light feed does: the retail lighting tables (wxl.light) given to the client's own day and night code. LightFeed
// takes effect at once, LockedLights when the world enters a map.

#pragma once

#include <string>

#include <wxl/Annotate.hpp>

struct WXL_SETTINGS("Light") LightSettings
{
    /// Feed the client's lighting from the retail tables: the bands of the retail light sets (colours, fog, water, sky)
    /// sampled by wxl.light instead of the client's LightIntBand and LightFloatBand rows, and the retail zone light
    /// polygons told to the client's near lights. Off: the client lights every set from its own bands, and only its own
    /// zone lights apply.
    WXL_SETTING() bool LightFeed = true;
    /// The maps lit by one Light everywhere, as map:Light pairs separated by commas (2863:15200): on such a map the
    /// client's lighting, its skybox and the light state the fog and the colour grading read are that Light's sets, as if
    /// the camera were always inside its inner radius; the map's other Lights and its zone lights are left out, so no
    /// transition between them. Read when the world enters a map. Empty (the default): every map is lit by the Lights
    /// around the camera.
    WXL_SETTING() std::string LockedLights = "";
};
