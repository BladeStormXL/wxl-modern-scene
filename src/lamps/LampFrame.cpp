// SPDX-License-Identifier: GPL-3.0-or-later
// The lamps of the world told to the renderer (see LampFrame.hpp).

#include "lamps/LampFrame.hpp"

#include "maplight/State.hpp"

#include <wxl/GxLamps.hpp>
#include <wxl/Log.hpp>
#include <wxl/Service.hpp>
#include <wxl/game/World.hpp>
#include <wxl/offsets/CGObject_C.hpp>
#include <wxl/offsets/CGUnit_C.hpp>
#include <wxl/offsets/CGxDevice.hpp>
#include <wxl/offsets/CM2Model.hpp>
#include <wxl/offsets/CM2Scene.hpp>
#include <wxl/offsets/CM2Shared.hpp>
#include <wxl/offsets/CMapStaticEntity.hpp>
#include <wxl/offsets/CWorldScene.hpp>
#include <wxl/offsets/M2Data.hpp>
#include <wxl/offsets/M2ModelBone.hpp>
#include <wxl/offsets/M2Sequence.hpp>
#include <wxl/offsets/World.hpp>
#include <wxl/offsets/free/G.hpp>

#include <intrin.h>

#include <cstdint>
#include <string>

namespace scene::lamps
{
    namespace
    {
        namespace off = wxl::offsets;
        using wxl::game::At;

        const wxl::Service<wxl::GxLamps> g_service;
        bool g_due = false;     ///< a world frame has begun and its lamps are not told yet
        bool g_noted = false;   ///< the models are followed as they are lit
        bool g_scenery = false; ///< the scenery's lights of this world frame are of use

        /// Made at the first frame that has a use for it, and kept.
        Lamps& All()
        {
            static Lamps& all = *new Lamps;
            return all;
        }

        Scenery& SceneryLights()
        {
            static Scenery& lights = *new Scenery;
            return lights;
        }

        const WXL_GxLampsApi* Api()
        {
            const wxl::GxLamps* service = g_service.Get();
            return service ? service->Table() : nullptr;
        }

        /// CM2Scene::m_lightGrid: the heads of its point lights, null until a light has been put in (CM2Light::Link 0x00834C70).
        constexpr size_t kLightGrid = 0x24;
        /// CGxDevice::m_textureTarget: two of three words, the texture the first.
        constexpr size_t kTargetSize = off::CGxDevice::fields::m_textureTarget_1_m_apiSpecific - off::CGxDevice::fields::m_textureTarget_0_m_apiSpecific;

        /// M2ModelLight: 0xD4 bytes, its CM2Light at +0x68 (CM2Model::AnimateST 0x00828A00).
        constexpr size_t kModelLight = 0xD4, kModelLightLight = 0x68;

        /// A model is being lit (CM2Model::SetupLighting 0x00831AF0): CM2Scene::Animate calls it for every model of the frame, and
        /// it calls itself for what hangs from one. The lights of a model of the scenery, or of one that hangs from it, are noted.
        void NoteLit(void* model)
        {
            namespace f = off::CM2Model::fields;
            const auto* lights = At<const uint8_t*>(model, f::m_lights);
            void* shared = At<void*>(model, f::m_shared);
            void* data = lights && shared ? At<void*>(shared, off::CM2Shared::fields::m_data) : nullptr;
            const uint32_t count = data ? At<uint32_t>(data, off::M2Data::fields::m_lights) : 0;
            void* scene = At<void*>(model, f::m_scene);
            if (!count || !scene || scene != *reinterpret_cast<void* const*>(off::World::s_m2Scene))
                return;
            void* root = model;
            while (void* parent = At<void*>(root, f::m_attachParent))
                root = parent;
            // The argument is an entity of the map only for this callback.
            if (At<uintptr_t>(root, f::m_lightingCallback) != off::CMapStaticEntity::ModelLightingCallback || !IsScenery(At<const void*>(root, f::m_lightingArg)))
                return;
            SceneryLights().Add(At<uint32_t>(scene, off::CM2Scene::fields::m_frameStamp), reinterpret_cast<const SceneLight*>(lights + kModelLightLight), count,
                                kModelLight);
        }

        /// The world is being drawn into a texture: not the picture the renderer lights.
        bool IntoTexture()
        {
            void* device = *reinterpret_cast<void* const*>(off::g_theGxDevicePtr);
            return device && (At<void*>(device, off::CGxDevice::fields::m_textureTarget) ||
                              At<void*>(device, off::CGxDevice::fields::m_textureTarget + kTargetSize));
        }

        /// The box a model is in, in its own space: those of the sequences its bones play (CM2Model::GetCurrentBoundingBox
        /// 0x00825750 takes the first bone's; the arms may play another). The box of the whole file spans all the model can do, some
        /// yards wider than its drawn body: it is taken only when the sequences have none.
        Box BoxOf(void* model, void* data)
        {
            namespace seq = off::M2Sequence::fields;
            namespace bone = off::M2ModelBone::fields;
            Box box;
            const uint8_t* bones = At<const uint8_t*>(model, off::CM2Model::fields::m_bones);
            const uint32_t boneCount = At<uint32_t>(data, off::M2Data::fields::m_bones_m_count);
            const uint8_t* sequences = At<const uint8_t*>(data, off::M2Data::fields::m_sequences_m_offset);
            const uint32_t sequenceCount = At<uint32_t>(data, off::M2Data::fields::m_sequences_m_count);
            uint32_t before = 0xFFFF;
            for (uint32_t i = 0; bones && sequences && i < boneCount; ++i)
            {
                const uint32_t playing = *reinterpret_cast<const uint16_t*>(bones + i * bone::kSize + bone::m_sequence_m_sequenceIndex);
                if (playing == before || playing >= sequenceCount)
                    continue;
                before = playing;
                box.Add(*reinterpret_cast<const Box*>(sequences + playing * seq::kSize + seq::m_bounds));
            }
            return box.Empty() ? *reinterpret_cast<const Box*>(static_cast<const uint8_t*>(data) + off::M2Data::fields::m_bounds) : box;
        }
        static_assert(sizeof(Box) == 24); // two corners, as the file has them

        /// `model` and all that hangs from it, into the ball: what the scene has animated in this frame (no other is drawn) and
        /// that has vertices: a model of particles alone draws nothing that is lit.
        void AddModel(Ball& ball, void* model, void* scene, uint32_t depth)
        {
            namespace f = off::CM2Model::fields;
            if (!model || depth > 8 || At<void*>(model, f::m_scene) != scene ||
                At<uint32_t>(model, f::m_frameStamp) != At<uint32_t>(scene, off::CM2Scene::fields::m_frameStamp))
                return;
            void* shared = At<void*>(model, f::m_shared);
            void* data = shared ? At<void*>(shared, off::CM2Shared::fields::m_data) : nullptr;
            if (data && At<uint32_t>(data, off::M2Data::fields::m_vertices))
                AddBox(ball, BoxOf(model, data), At<const float[16]>(model, f::m_matrixF4), At<const float[16]>(scene, off::CM2Scene::fields::m_viewInv));
            uint32_t children = 0;
            for (void* child = At<void*>(model, f::m_attachList); child && children < 64; child = At<void*>(child, f::m_attachNext), ++children)
                AddModel(ball, child, scene, depth + 1);
        }

        /// The player's character. False when none is in the world.
        bool Character(void* scene, Carrier& out)
        {
            namespace world = wxl::game::world;
            const unsigned long long guid = world::ActivePlayerGuid();
            void* unit = guid ? world::ResolveObject(guid, world::kTypeMaskPlayer) : nullptr;
            if (!unit)
                return false;
            float feet[3];
            world::Position(unit, feet);
            out.feet = {feet[0], feet[1], feet[2]};
            // CGUnit_C::GetFacing 0x006E6F40: where it moves and looks, its transport's turn included. The body that is drawn
            // turns by another number (GetRenderFacing 0x007156A0), on a side step among others.
            out.facing = world::Facing(unit);
            if (scene)
            {
                // The mount's model carries the rider's (GetObjectModel 0x006E6F80); while they are put together each is alone.
                AddModel(out.drawn, At<void*>(unit, off::CGUnit_C::fields::m_mountModel), scene, 0);
                AddModel(out.drawn, At<void*>(unit, off::CGObject_C::fields::m_worldModel), scene, 0);
            }
            return true;
        }

        void Tell()
        {
            if (!g_due)
                return;
            const WXL_GxLampsApi* api = Api();
            if (!api || !api->Available())
            {
                g_due = false;
                return;
            }
            if (IntoTexture())
                return;
            g_due = false;
            const uint64_t start = __rdtsc();
            Lamps& lamps = All();
            if (!lamps.Ready(api))
                return;
            const maplight::State& state = maplight::State::Instance();
            const float* camera = reinterpret_cast<const float*>(off::CWorldScene::s_camPos);
            void* scene = *reinterpret_cast<void* const*>(off::World::s_m2Scene);
            Frame frame;
            frame.map = state.ActivePool();
            frame.generation = state.Generation();
            frame.colours = state.ColourStamp();
            frame.camera = {camera[0], camera[1], camera[2]};
            if (scene)
            {
                frame.heads = At<const SceneLight* const*>(scene, kLightGrid);
                frame.stamp = At<uint32_t>(scene, off::CM2Scene::fields::m_frameStamp);
            }
            frame.scenery = g_noted ? &SceneryLights() : nullptr;
            Carrier character;
            if (Character(scene, character))
                frame.character = &character;
            lamps.Tell(api, frame);
            Teller& told = lamps.Told();
            told.Counts().ticks += __rdtsc() - start;
            if (const std::string refusal = told.TakeRefusal(); !refusal.empty())
                wxl::Log::Warn("lamps: the renderer refused a list, which is not told again: {}", refusal);
        }
    }

    void Hook::Start()
    {
        m_told = wxl::Intercept<void(__cdecl*)(), off::CGUnit_C::UpdateMissileTrajectoryTargeting>().Before([](auto&) { Tell(); });
        if (!m_told)
            wxl::Log::Warn("lamps: the world's drawing could not be followed: no lamp is told to the renderer");
        m_lit = wxl::Intercept<off::CM2Model::SetupLightingFn, off::CM2Model::SetupLighting>().Before([](auto& call) {
            if (g_scenery)
                NoteLit(call.template Arg<0>());
        });
        g_noted = static_cast<bool>(m_lit);
        if (!g_noted)
            wxl::Log::Warn("lamps: the models' lighting could not be followed: on a map with a light file no light of a model is told to "
                           "the renderer");
    }

    void WorldFrame()
    {
        g_due = true;
        const WXL_GxLampsApi* api = maplight::State::Instance().Active() ? Api() : nullptr;
        g_scenery = api && api->Available();
    }

    void WorldLeave()
    {
        g_due = g_scenery = false;
        if (const WXL_GxLampsApi* api = Api(); api && api->Available())
            All().Leave(api);
    }

    Teller::Minute TakeMinute()
    {
        const WXL_GxLampsApi* api = Api();
        return api && api->Available() ? All().Told().TakeMinute() : Teller::Minute{};
    }
}
