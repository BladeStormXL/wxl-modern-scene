// SPDX-License-Identifier: GPL-3.0-or-later
// A map lit by one Light (LockedLights): the setting's text read, the Light a map is locked to, and the map's lights as
// DayNight::LightLoad made them narrowed to that Light, or left as they were on a map without a lock.

#include "Check.hpp"

#include "light/MapLock.hpp"

#include <cstdint>

namespace
{
    using check::Check;
    using namespace scene::light;

    LightRec Light(int32_t id, int32_t map, float x)
    {
        LightRec r{};
        r.m_id = id;
        r.m_continentID = map;
        r.m_gameCoords[0] = x;
        r.m_gameFalloff[0] = 100.0f;
        r.m_gameFalloff[1] = 200.0f;
        r.m_lightParamsID[0] = id + 1000;
        return r;
    }

    void Parsing()
    {
        const MapLocks one = ParseMapLocks("2863:15200");
        Check(one.locks.size() == 1 && one.locks[0].map == 2863 && one.locks[0].lightId == 15200 && one.refused.empty(),
              "one pair is read");

        const MapLocks many = ParseMapLocks("  2863:15200, 1:5 ;530:42\t");
        Check(many.locks.size() == 3 && LockedLightOf(many, 1) == 5 && LockedLightOf(many, 530) == 42 && many.refused.empty(),
              "pairs separated by commas, semicolons and spaces are read");

        const MapLocks bad = ParseMapLocks("2863:15200, 2863:14563, 12, x:3, 7:0, 8:-1, 9:4x, :5");
        Check(bad.locks.size() == 1 && LockedLightOf(bad, 2863) == 15200, "the first pair of a map is kept");
        Check(bad.refused.size() == 7 && bad.refused[0] == "2863:14563" && bad.refused[1] == "12" && bad.refused[6] == ":5",
              "a map named again, a lone number, a word, Light 0, a negative Light, trailing letters, no map: refused as written");

        Check(ParseMapLocks("").locks.empty() && ParseMapLocks("").refused.empty() && ParseMapLocks(" , ;").locks.empty(),
              "an empty setting locks nothing and refuses nothing");
        Check(LockedLightOf(one, 0) == 0 && LockedLightOf(one, 2864) == 0 && LockedLightOf(MapLocks{}, 2863) == 0,
              "a map the setting does not name is not locked");
    }

    void Find()
    {
        const LightRec records[4] = {Light(1, 0, 0.0f), Light(14563, 2863, 10.0f), Light(15200, 2863, 20.0f), Light(15200, 1, 30.0f)};
        Check(FindLight(records, 4, 2863, 15200) == &records[2], "the Light of the locked map is found");
        Check(FindLight(records, 4, 1, 15200) == &records[3], "the same id on another map is that map's record");
        Check(!FindLight(records, 4, 2863, 99) && !FindLight(records, 4, 530, 15200) && !FindLight(nullptr, 4, 2863, 15200) &&
                  !FindLight(records, 4, 2863, 0),
              "an id the map does not hold, a map without it, no table, Light 0: none");
        Check(LeftOut(records, 4, 2863, &records[2]) == 1 && LeftOut(records, 4, 2863, nullptr) == 2,
              "the map's positioned Lights other than the locked one are counted as left out");
    }

    void LockOn()
    {
        // As DayNight::LightLoad leaves them for a map without a global light: the client's Light 1, then the map's lights.
        const LightRec records[4] = {Light(1, 0, 0.0f), Light(14563, 2863, 10.0f), Light(14565, 2863, 15.0f), Light(15200, 2863, 20.0f)};
        const LightRec* area[3] = {&records[0], &records[1], &records[3]};
        uint32_t count = 3;
        const uint32_t locked = LockedLightOf(ParseMapLocks("2863:15200"), 2863);
        Check(LockAreaLights(area, count, FindLight(records, 4, 2863, locked)), "the lock applies");
        Check(count == 1 && area[0] == &records[3], "the locked Light alone, in slot 0 (lit at full weight, nothing blended)");
        Check(area[0]->m_lightParamsID[0] == 16200, "its clear set is the one the client lights the map with");
    }

    void LockOff()
    {
        const LightRec records[3] = {Light(1, 0, 0.0f), Light(14563, 2863, 10.0f), Light(15200, 2863, 20.0f)};
        const LightRec* area[3] = {&records[0], &records[1], &records[2]};
        uint32_t count = 3;
        // A map the setting does not name: no Light, the array as the client made it.
        const uint32_t locked = LockedLightOf(ParseMapLocks("2863:15200"), 530);
        Check(locked == 0 && !LockAreaLights(area, count, FindLight(records, 3, 530, locked)), "no lock on a map not named");
        Check(count == 3 && area[0] == &records[0] && area[1] == &records[1] && area[2] == &records[2],
              "the map's lights unchanged without a lock");
        // A named Light the table does not hold for the map: unchanged too.
        Check(!LockAreaLights(area, count, FindLight(records, 3, 2863, 99)) && count == 3 && area[0] == &records[0],
              "the map's lights unchanged when the locked Light is missing");
        uint32_t none = 0;
        Check(!LockAreaLights(area, none, &records[2]) && none == 0 && !LockAreaLights(nullptr, count, &records[2]) && count == 3,
              "no array, or an empty one, is left alone");
    }
}

int main()
{
    Parsing();
    Find();
    LockOn();
    LockOff();
    return check::Finish();
}
