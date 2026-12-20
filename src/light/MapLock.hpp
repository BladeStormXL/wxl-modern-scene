// SPDX-License-Identifier: GPL-3.0-or-later
// A map lit by one Light everywhere (the LockedLights setting): the setting's text read, the Light a map is locked to, and
// the map's lights the client chose at the map's load (DayNight::LightLoad) narrowed to that one. No client code: the tests
// link it.
//
// DayNight::LightLoad fills the map's lights: slot 0 the map's global light (else the client's Light 1), then every Light of
// the map with a position. DayNight::SetColors lights the world from slot 0's sets at full weight and DayNight::DoAreaLights
// blends the slots from 1 on by the camera's distance. With the locked Light alone in slot 0, the camera is always as deep
// inside it as inside its inner radius, and no other Light of the map is blended.

#pragma once

#include "light/LightOrigin.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace scene::light
{
    /// One map and the Light it is lit by everywhere.
    struct MapLock
    {
        int32_t map = 0;
        uint32_t lightId = 0;
    };

    /// The setting's text read: map:Light pairs separated by commas, spaces or semicolons ("2863:15200"). A pair that is not
    /// two whole numbers, a Light 0, or a map named a second time is refused (kept as written, for the log); the first pair of
    /// a map is the one kept.
    struct MapLocks
    {
        std::vector<MapLock> locks;
        std::vector<std::string> refused;
    };
    MapLocks ParseMapLocks(std::string_view text);

    /// The Light `map` is locked to; 0: none, the map is lit by its Light spheres around the camera.
    uint32_t LockedLightOf(const MapLocks& locks, int32_t map);

    /// The record of Light `lightId` lighting `map` among `count` records; null when the table holds none.
    const LightRec* FindLight(const LightRec* records, uint32_t count, int32_t map, uint32_t lightId);

    /// The map's lights as DayNight::LightLoad left them (`data` holds `count` records) narrowed to `light`: slot 0 is
    /// `light` and the count 1. False, and nothing changed, without a light or an array.
    bool LockAreaLights(const LightRec** data, uint32_t& count, const LightRec* light);

    /// The lights of `map` with a position the lock leaves out of the blend: those of `records` other than `light`.
    uint32_t LeftOut(const LightRec* records, uint32_t count, int32_t map, const LightRec* light);
}
