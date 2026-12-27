// SPDX-License-Identifier: GPL-3.0-or-later
// The lamps told to the renderer through wxl.gxlamps: which list goes to which source, what was answered, and what the log says
// of it. No client code: linked by the DLL and the tests.

#pragma once

#include "lamps/LampSources.hpp"

#include <wxl/abi/GxLamps.h>

#include <cstdint>
#include <string>
#include <vector>

namespace scene::lamps
{
    /// The sources this extension tells.
    inline constexpr uint32_t kSources[] = {WXL_GX_LAMPS_SOURCE_MAP, WXL_GX_LAMPS_SOURCE_MODELS, WXL_GX_LAMPS_SOURCE_CHARACTER};
    inline constexpr size_t kSourceCount = sizeof(kSources) / sizeof(kSources[0]);

    /// The calls to the renderer. The list of a source is sent when it is not the one the renderer answered to last; one that was
    /// refused is not sent again; one that came too early or too late is sent in the next frame, which makes its list anew.
    class Teller
    {
    public:
        Teller();

        /// Whether the renderer lights with the lamps now. A session other than the last one's: nothing told stands.
        bool Ready(const WXL_GxLampsApi* api);

        /// The list of the source kSources[which], in a frame and after Ready().
        void Tell(const WXL_GxLampsApi* api, size_t which, const List& list);

        /// Why a list was refused, once a session and source; empty otherwise.
        std::string TakeRefusal();

        /// Counts since the last TakeMinute.
        struct Minute
        {
            uint64_t frames = 0, sent = 0, late = 0, refused = 0;
            uint64_t lamps[kSourceCount] = {}; ///< summed over the frames
            uint64_t ticks = 0;                ///< time, in the counter its caller reads
        };
        Minute& Counts() { return m_minute; }
        Minute TakeMinute();

    private:
        struct Source
        {
            std::vector<WXL_GxLamp> last; ///< the list last answered to
            uint32_t count = 0;
            bool answered = false; ///< the renderer has it, or refused it
            bool complained = false;
        };
        Source m_sources[kSourceCount];
        uint32_t m_session = 0;
        std::string m_refusal;
        Minute m_minute;
    };

    /// What a frame's lists are made from.
    struct Frame
    {
        const Pool* map = nullptr; ///< null: the map has no light file
        uint32_t generation = 0, colours = 0;
        Vec3 camera{};
        const SceneLight* const* heads = nullptr; ///< the heads of the world scene's lights, null for none
        uint32_t stamp = 0;                       ///< the number of the scene's frame
        Scenery* scenery = nullptr;               ///< the lights of the scenery's models, null when they cannot be told apart
        const Carrier* character = nullptr;       ///< null: no character is in the world
    };

    /// The three lists made and told. On a map with lights of its file the scenery's models' own are not told: the file has the
    /// lamps of that scenery already, and a doodad out of view takes its light along. When they cannot be told apart, no light
    /// of a model is told there. Assumed: retail lights its maps by the file and not by its doodads' own lights.
    class Lamps
    {
    public:
        Lamps();
        /// False when the renderer takes no lamps: nothing else is done, and nothing of the client need be read.
        bool Ready(const WXL_GxLampsApi* api) { return m_teller.Ready(api); }
        /// After Ready() answered true.
        void Tell(const WXL_GxLampsApi* api, const Frame& frame);
        /// The world is left: no lamp stays, as far as the renderer takes the call now.
        void Leave(const WXL_GxLampsApi* api);
        Teller& Told() { return m_teller; }

    private:
        MapLamps m_map;
        ModelLamps m_models;
        std::vector<const SceneLight*> m_lights;
        Teller m_teller;
    };
}
