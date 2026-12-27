// SPDX-License-Identifier: GPL-3.0-or-later
// The three lists of lamps told to the renderer: those of the map's light file, those of the client's model lights, and the one
// the player's character carries. No client code but its layouts: linked by the DLL and the tests. No list allocates once made.

#pragma once

#include "lamps/LampFit.hpp"
#include "maplight/Pool.hpp"

#include <wxl/abi/GxLamps.h>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace scene::lamps
{
    using maplight::Pool;
    using maplight::SceneLight;

    /// A list as it is told.
    struct List
    {
        const WXL_GxLamp* lamps = nullptr;
        uint32_t count = 0;
    };

    /// The lamp keeps the rules of wxl/abi/GxLamps.h.
    bool Fits(const WXL_GxLamp& lamp);

    /// The map's lamps, each once, points and spots, from the lights made from its file. The colour is the file's times its
    /// strength as it is (it is linear light already), times the scale and the flicker of the frame. A map with more than a
    /// source may have gives those nearest to the camera, chosen again when it has gone kMoved yards.
    class MapLamps
    {
    public:
        MapLamps();
        /// `generation` and `colours` are the numbers of the lights and of their colours (State::Generation, ColourStamp).
        List Make(const Pool* pool, uint32_t generation, uint32_t colours, const Vec3& camera);
        void Forget() { m_pool = nullptr; }

    private:
        static constexpr float kMoved = 10.0f;
        void Choose(const Pool& pool, const Vec3& camera);

        const Pool* m_pool = nullptr;
        uint32_t m_generation = 0, m_colours = 0;
        Vec3 m_camera{};
        std::vector<uint32_t> m_order; ///< the pool's lights, the chosen ones first
        std::vector<uint32_t> m_index; ///< a lamp's light
        std::vector<WXL_GxLamp> m_lamps;
    };

    /// The heads of a scene's point lights: 64 by 64 squares of 20 yards (CM2Light::Link 0x00834C70).
    inline constexpr size_t kGridHeads = 64 * 64;

    /// The scene's point lights that shine in this frame, as the client's own selection takes them (CM2Scene::SelectLights
    /// 0x0081E400): those of the models animated in the frame, whose number is `stamp`, and that are switched on. Left out: the
    /// lights that belong to no scene, which no model has: those this extension makes for the map's file are so.
    void Gather(const SceneLight* const* heads, uint32_t stamp, std::vector<const SceneLight*>& lights);

    /// The most lights gathered in a frame.
    inline constexpr size_t kGatheredMost = 4096;

    /// What a model stands for on the map, from the entity its lighting callback is given: the scenery, which is the map's
    /// doodads and those of its buildings (CMapDoodadDef, type bit 0x40 at +0x08, set by its constructor 0x007C21E0). The world's
    /// objects are made of the same class by CWorld::ObjectCreate 0x00783500, which marks them (bit 0x10 of the flags at +0x7C) and
    /// alone does: they are no scenery. Units, what is cast and what flies are of another class.
    bool IsScenery(const void* entity);

    /// The lights of the scenery's models in one frame of the scene. A light does not lead back to its model: they are noted as
    /// the models are lit.
    class Scenery
    {
    public:
        Scenery() { m_lights.reserve(kGatheredMost); }
        /// The `count` lights of a model, `stride` bytes from one to the next, in the scene's frame `stamp`: those of another
        /// frame are forgotten.
        void Add(uint32_t stamp, const SceneLight* first, uint32_t count, size_t stride);
        /// Takes the lights noted in the frame `stamp` out of `lights`; the others keep their order.
        void TakeOut(uint32_t stamp, std::vector<const SceneLight*>& lights);

    private:
        uint32_t m_stamp = 0;
        std::vector<const SceneLight*> m_lights;
    };

    /// The lamps of the model lights: up to three a light, in its place (LampFit.hpp).
    class ModelLamps
    {
    public:
        /// The lights a source has room for, the nearest to the camera when there are more.
        static constexpr size_t kLights = WXL_GX_LAMPS_MAX_LAMPS / kLampsOfALight;

        ModelLamps();
        /// `lights` may be put in another order.
        List Make(std::vector<const SceneLight*>& lights, const Vec3& camera);

    private:
        /// The lamps of a colour and three terms, kept: most lights do not change from a frame to the next.
        struct Kept
        {
            float key[6];
            bool made, shines;
            Fit fit;
            float colour[3]; ///< in linear light, the brightest channel 1
        };
        const Kept& Of(const SceneLight& light);

        std::vector<Kept> m_kept;
        std::vector<WXL_GxLamp> m_lamps;
    };

    /// A ball around things, grown as they are added.
    struct Ball
    {
        Vec3 middle{};
        float reach = 0.0f; ///< 0: nothing in it
        void Add(const Vec3& centre, float radius);
    };

    /// A box of a model, in its own space.
    struct Box
    {
        Vec3 least{}, most{};
        bool Empty() const { return !(most.x > least.x || most.y > least.y || most.z > least.z); }
        void Add(const Box& other);
    };

    /// The ball around `box` after `toView`, then `toWorld`: the client's matrices, four rows of four, a point on the left.
    void AddBox(Ball& ball, const Box& box, const float (&toView)[16], const float (&toWorld)[16]);

    /// The player's character in the world.
    struct Carrier
    {
        Vec3 feet{};
        float facing = 0.0f; ///< radians, from +x towards +y
        Ball drawn;          ///< around all that is drawn of it
    };

    /// The lamp a character carries: 1.15 yards ahead, 3.2 above its feet, white, whole to 3 yards, nothing from 9 on.
    WXL_GxLamp LampOf(const Carrier& carrier);
}
