// SPDX-License-Identifier: GPL-3.0-or-later
// A map lit by one Light everywhere (see MapLock.hpp).

#include "light/MapLock.hpp"

#include <algorithm>
#include <charconv>

namespace scene::light
{
    namespace
    {
        bool Separator(char c) { return c == ',' || c == ';' || c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

        template <class T>
        bool Whole(std::string_view text, T& out)
        {
            if (text.empty())
                return false;
            const char* end = text.data() + text.size();
            const auto [at, error] = std::from_chars(text.data(), end, out);
            return error == std::errc{} && at == end;
        }

        bool Pair(std::string_view item, MapLock& lock)
        {
            const size_t colon = item.find(':');
            if (colon == std::string_view::npos)
                return false;
            return Whole(item.substr(0, colon), lock.map) && Whole(item.substr(colon + 1), lock.lightId) && lock.lightId != 0;
        }
    }

    MapLocks ParseMapLocks(std::string_view text)
    {
        MapLocks out;
        size_t at = 0;
        while (at < text.size())
        {
            while (at < text.size() && Separator(text[at]))
                ++at;
            size_t end = at;
            while (end < text.size() && !Separator(text[end]))
                ++end;
            if (end == at)
                break;
            const std::string_view item = text.substr(at, end - at);
            at = end;
            MapLock lock;
            const bool named = Pair(item, lock) &&
                               std::none_of(out.locks.begin(), out.locks.end(), [&](const MapLock& l) { return l.map == lock.map; });
            if (named)
                out.locks.push_back(lock);
            else
                out.refused.emplace_back(item);
        }
        return out;
    }

    uint32_t LockedLightOf(const MapLocks& locks, int32_t map)
    {
        for (const MapLock& lock : locks.locks)
            if (lock.map == map)
                return lock.lightId;
        return 0;
    }

    const LightRec* FindLight(const LightRec* records, uint32_t count, int32_t map, uint32_t lightId)
    {
        if (!records || !lightId)
            return nullptr;
        for (uint32_t i = 0; i < count; ++i)
            if (records[i].m_continentID == map && static_cast<uint32_t>(records[i].m_id) == lightId)
                return &records[i];
        return nullptr;
    }

    bool LockAreaLights(const LightRec** data, uint32_t& count, const LightRec* light)
    {
        if (!data || !light || !count)
            return false;
        data[0] = light;
        count = 1;
        return true;
    }

    uint32_t LeftOut(const LightRec* records, uint32_t count, int32_t map, const LightRec* light)
    {
        uint32_t left = 0;
        if (!records)
            return 0;
        for (uint32_t i = 0; i < count; ++i)
        {
            const LightRec& r = records[i];
            const bool positioned = r.m_gameCoords[0] != 0.0f || r.m_gameCoords[1] != 0.0f || r.m_gameCoords[2] != 0.0f;
            left += r.m_continentID == map && positioned && &r != light ? 1 : 0;
        }
        return left;
    }
}
