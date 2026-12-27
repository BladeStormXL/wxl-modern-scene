// SPDX-License-Identifier: GPL-3.0-or-later
// The lamps of the world told to the renderer that draws the client's GX stream itself (wxl.gxlamps): those of the map's light
// file, those of the client's model lights and the one the player's character carries.

#pragma once

#include "lamps/LampTeller.hpp"

#include <wxl/Intercept.hpp>

namespace scene::lamps
{
    /// The place in the frame where the lamps are told: CWorldScene::Render 0x0079A870, between CM2Scene::Animate 0x00821A20, which
    /// puts the models' lights of the frame in their places, and CWorldScene::RenderChunks 0x00798DA0, where the ground is drawn.
    /// CGUnit_C::UpdateMissileTrajectoryTargeting 0x006FDA20 is called there and nowhere else. (Animate itself may be
    /// replaced whole by another extension, and what follows it in its chain is not called then.)
    class Hook
    {
    public:
        void Start();

    private:
        wxl::Interception m_told, m_lit;
    };

    /// The start of a world frame (OnWorldRender) with a map: its lamps are told at the first pass of the hook after it.
    void WorldFrame();

    /// The world is left.
    void WorldLeave();

    /// The minute's counts, for the log. Ticks are the processor's counter.
    Teller::Minute TakeMinute();
}
