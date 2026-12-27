// SPDX-License-Identifier: GPL-3.0-or-later
// The lamps told to the renderer (see LampTeller.hpp).

#include "lamps/LampTeller.hpp"

#include <cstring>
#include <utility>

namespace scene::lamps
{
    Teller::Teller()
    {
        for (Source& s : m_sources)
            s.last.reserve(WXL_GX_LAMPS_MAX_LAMPS);
    }

    bool Teller::Ready(const WXL_GxLampsApi* api)
    {
        if (!api || !api->Available())
            return false;
        const uint32_t session = api->Session();
        if (session != m_session)
        {
            m_session = session;
            for (Source& s : m_sources)
                s.answered = s.complained = false;
        }
        return true;
    }

    void Teller::Tell(const WXL_GxLampsApi* api, size_t which, const List& list)
    {
        Source& s = m_sources[which];
        m_minute.lamps[which] += list.count;
        const size_t bytes = size_t{list.count} * sizeof(WXL_GxLamp);
        if (s.answered && s.count == list.count && (bytes == 0 || std::memcmp(s.last.data(), list.lamps, bytes) == 0))
            return;
        const uint32_t answer = api->Tell(kSources[which], list.count ? list.lamps : nullptr, sizeof(WXL_GxLamp), list.count);
        ++m_minute.sent;
        if (answer != WXL_GX_LAMPS_OK && answer != WXL_GX_LAMPS_INVALID)
        {
            ++m_minute.late;
            return;
        }
        if (answer == WXL_GX_LAMPS_INVALID)
        {
            ++m_minute.refused;
            if (!std::exchange(s.complained, true))
            {
                const char* why = api->LastError();
                m_refusal = "source " + std::to_string(kSources[which]) + ", " + std::to_string(list.count) + " lamps: " + (why ? why : "");
            }
        }
        s.last.assign(list.lamps, list.lamps + list.count);
        s.count = list.count;
        s.answered = true;
    }

    std::string Teller::TakeRefusal() { return std::exchange(m_refusal, {}); }

    Teller::Minute Teller::TakeMinute() { return std::exchange(m_minute, {}); }

    Lamps::Lamps() { m_lights.reserve(kGatheredMost); }

    void Lamps::Tell(const WXL_GxLampsApi* api, const Frame& frame)
    {
        ++m_teller.Counts().frames;
        m_teller.Tell(api, 0, m_map.Make(frame.map, frame.generation, frame.colours, frame.camera));
        // A map whose scenery cannot be told apart from the rest has no model light at all.
        Gather(frame.map && !frame.scenery ? nullptr : frame.heads, frame.stamp, m_lights);
        if (frame.map && frame.scenery)
            frame.scenery->TakeOut(frame.stamp, m_lights);
        m_teller.Tell(api, 1, m_models.Make(m_lights, frame.camera));
        WXL_GxLamp lamp;
        List character;
        if (frame.character)
        {
            lamp = LampOf(*frame.character);
            if (Fits(lamp))
                character = {&lamp, 1};
        }
        m_teller.Tell(api, 2, character);
    }

    void Lamps::Leave(const WXL_GxLampsApi* api)
    {
        m_map.Forget();
        if (!Ready(api))
            return;
        for (size_t i = 0; i < kSourceCount; ++i)
            m_teller.Tell(api, i, {});
    }
}
