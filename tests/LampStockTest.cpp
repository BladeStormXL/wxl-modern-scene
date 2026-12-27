// SPDX-License-Identifier: GPL-3.0-or-later
// What the lamps are read from (src/lamps/LampFrame.cpp) as the 12340 client image has it: the place in the frame where they are
// told, the scene's lights, a model's box and its matrices, its lights and what it stands for on the map, the character's models
// and facing. Skipped (77) without the client image (the path in WXL_WOW_EXE, or the first argument).

#include "StockImage.hpp"

#include "maplight/Pool.hpp"

#include <wxl/offsets/CGObject_C.hpp>
#include <wxl/offsets/CGUnit_C.hpp>
#include <wxl/offsets/CM2Model.hpp>
#include <wxl/offsets/CM2Scene.hpp>
#include <wxl/offsets/CM2Shared.hpp>
#include <wxl/offsets/CMapStaticEntity.hpp>
#include <wxl/offsets/M2Data.hpp>
#include <wxl/offsets/M2ModelBone.hpp>
#include <wxl/offsets/M2Sequence.hpp>
#include <wxl/offsets/World.hpp>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

namespace
{
    using wxl::stock::Check;
    using scene::maplight::SceneLight;

    namespace off = wxl::offsets;

    bool Bytes(uintptr_t at, std::initializer_list<uint8_t> want)
    {
        return std::memcmp(reinterpret_cast<const void*>(at), std::vector<uint8_t>(want).data(), want.size()) == 0;
    }

    /// `opcode`, then a 32-bit number.
    bool With(uintptr_t at, std::initializer_list<uint8_t> opcode, size_t number)
    {
        uint32_t n;
        std::memcpy(&n, reinterpret_cast<const void*>(at + opcode.size()), sizeof n);
        return Bytes(at, opcode) && n == number;
    }

    /// Where the call at `at` leads; 0 when no call is there.
    uintptr_t Called(uintptr_t at)
    {
        int32_t way;
        std::memcpy(&way, reinterpret_cast<const void*>(at + 1), sizeof way);
        return *reinterpret_cast<const uint8_t*>(at) == 0xE8 ? at + 5 + static_cast<uintptr_t>(way) : 0;
    }

    void Place()
    {
        // CWorldScene::Render: the scene animated, then the hook's function, then the shadows, the projection, the fog and the
        // ground (CWorldScene::RenderChunks 0x00798DA0).
        Check(Called(0x0079AC13) == off::CM2Scene::Animate && Called(0x0079AC1C) == off::CGUnit_C::UpdateMissileTrajectoryTargeting &&
                  Called(0x0079AC21) == 0x007BB570 && Called(0x0079AC30) == 0x00798DA0,
              "CWorldScene::Render: Animate, UpdateMissileTrajectoryTargeting, then RenderChunks");
        uint32_t callers = 0;
        for (uintptr_t at = 0x00401000; at < 0x009DD000; ++at)
            callers += Called(at) == off::CGUnit_C::UpdateMissileTrajectoryTargeting ? 1 : 0;
        Check(callers == 1, "no other call of UpdateMissileTrajectoryTargeting");
    }

    void Lights()
    {
        // CM2Light::Link: no scene, or not visible, and it is not put in; a point goes to one of 0x4000 bytes of heads at
        // [scene + 0x24], by its place times 1/20; then it is the first of its square.
        const uintptr_t link = 0x00834C70;
        Check(Bytes(link + 0x09, {0x83, 0x7E, offsetof(SceneLight, visible), 0x00}) && Bytes(link + 0x13, {0x8B, 0x06, 0x85, 0xC0, 0x0F, 0x84}) &&
                  Bytes(link + 0x1D, {0x83, 0x7E, offsetof(SceneLight, type), 0x01}) && Bytes(link + 0x27, {0x83, 0x78, 0x24, 0x00}) &&
                  With(link + 0x39, {0x68}, 64 * 64 * 4),
              "CM2Light::Link: visible +0x60, scene +0, type +8 (1 a point), 64 x 64 heads at the scene's +0x24");
        Check(Bytes(link + 0x5D, {0xD9, 0x46, offsetof(SceneLight, position) + 4}) && Bytes(link + 0x93, {0xD9, 0x46, offsetof(SceneLight, position)}) &&
                  Bytes(link + 0xD7, {0x8D, 0x46, offsetof(SceneLight, next)}) && *reinterpret_cast<const float*>(0x00AF59D4) == 0.05f,
              "its place +0xC, the next +0x68, squares of 20 yards");
        // CM2Scene::SelectLights: a light of the grid counts when it has no scene or its stamp is the scene's.
        const uintptr_t select = off::CM2Scene::SelectLights;
        Check(Bytes(select + 0x137, {0x83, 0x39, 0x00, 0x8B, 0x71, offsetof(SceneLight, next), 0x74}) &&
                  Bytes(select + 0x13F, {0x8B, 0x41, offsetof(SceneLight, stamp)}) && Bytes(select + 0x145, {0x3B, 0x42, off::CM2Scene::fields::m_frameStamp}) &&
                  *reinterpret_cast<const float*>(0x00AF58A0) == 0.05f && Bytes(select + 0x126, {0x8B, 0x52, 0x24}),
              "CM2Scene::SelectLights: a light's stamp +4 against the scene's +0x14");
    }

    void Models()
    {
        // CM2Model::GetCurrentBoundingBox: the box of the first bone's sequence, the model's matrix to the view and the scene's way
        // back from it.
        const uintptr_t box = 0x00825750;
        Check(Bytes(box + 0x22, {0x8B, 0x46, off::CM2Model::fields::m_shared}) && With(box + 0x25, {0x8B, 0x80}, off::CM2Shared::fields::m_data) &&
                  Bytes(box + 0x3A, {0x8B, 0x4E, off::CM2Model::fields::m_scene}) && With(box + 0x3D, {0x81, 0xC1}, off::CM2Scene::fields::m_viewInv) &&
                  With(box + 0x44, {0x8D, 0x96}, off::CM2Model::fields::m_matrixF4) && With(box + 0x6F, {0x81, 0xC2}, off::M2Data::fields::m_bounds),
              "a model's shared +0x2C, its data +0x150, its scene +0x28, its matrix +0xF4, the scene's +0xC4, the file's box +0xA0");
        Check(With(box + 0x88, {0x8B, 0x8E}, off::CM2Model::fields::m_bones) &&
                  Bytes(box + 0x8E, {0x0F, 0xB7, 0x51, off::M2ModelBone::fields::m_sequence_m_sequenceIndex}) &&
                  Bytes(box + 0x92, {0x8B, 0x40, off::M2Data::fields::m_sequences_m_offset}) && Bytes(box + 0x96, {0xC1, 0xE2, 0x06}) &&
                  Bytes(box + 0x9A, {0x8D, 0x7C, 0x02, off::M2Sequence::fields::m_bounds}) && off::M2Sequence::fields::kSize == 64,
              "its bones +0x94, a bone's sequence +0x48, the sequences +0x20 of 64 bytes, a sequence's box +0x20");
    }

    void SceneryModels()
    {
        // CM2Model::SetupLighting: the model it hangs from, the callback given the model, its lighting and the argument; then
        // itself for each model that hangs from it.
        const uintptr_t lit = off::CM2Model::SetupLighting;
        Check(Bytes(lit + 0x09, {0x8B, 0x46, off::CM2Model::fields::m_attachParent}) && With(lit + 0x6D, {0x8B, 0x86}, off::CM2Model::fields::m_lightingCallback) &&
                  With(lit + 0x77, {0x8B, 0x96}, off::CM2Model::fields::m_lightingArg) && Bytes(lit + 0x7D, {0x52, 0x57, 0x56, 0xFF, 0xD0}) && Called(lit + 0xA2) == lit,
              "CM2Model::SetupLighting: parent +0x48, callback +0x2AC, its argument +0x2B0; called for what hangs from the model too");
        uint32_t calls = 0;
        for (uintptr_t at = off::CM2Scene::Animate; at < off::CM2Scene::Animate + 0x400; ++at)
            calls += Called(at) == lit ? 1 : 0;
        Check(calls > 0, "CM2Scene::Animate lights its models by it");
        // CM2Model::AnimateST goes through the model's lights.
        Check(With(0x00828A77, {0x39, 0x97}, off::M2Data::fields::m_lights) && With(0x00828A90, {0x8B, 0xB3}, off::CM2Model::fields::m_lights) &&
                  Bytes(0x00828AF1, {0x8D, 0x4E, 0x68}) && With(0x00828B95, {0x81, 0x45, 0xF8}, 0xD4),
              "a model's lights +0x1D0, their number at its data's +0x108, 0xD4 bytes each, the scene's light at +0x68");
        // CMapStaticEntity::ModelLightingCallback is set in nine places, each with an entity of the map.
        uint32_t set = 0;
        for (uintptr_t at = 0x00401000; at < 0x009DD000; ++at)
            set += Bytes(at, {0xC7, 0x80, 0xAC, 0x02, 0x00, 0x00, 0xD0, 0x0C, 0x78, 0x00}) ? 1 : 0;
        Check(set == 9 && off::CMapStaticEntity::ModelLightingCallback == 0x00780CD0, "the callback of the map's entities, where it is set");
        // CMapDoodadDef's constructor; CWorld::ObjectCreate, which makes the world's objects of the same class; the preparation of
        // the map's doodads (0x007B5500), which passes over those.
        Check(Bytes(0x007C232A, {0x66, 0x83, 0x4E, 0x08, 0x40}) && Bytes(0x007835E1, {0x81, 0x4E, 0x7C, 0x10, 0x20, 0x00, 0x00}) &&
                  Bytes(0x007B56A6, {0xF6, 0x43, 0x7C, 0x10}),
              "a doodad's type 0x40 at +0x08, the mark 0x10 at +0x7C of one that is an object of the world");
    }

    void Character()
    {
        // CGUnit_C::GetObjectModel: the mount's model, else the unit's.
        Check(With(0x006E6F80, {0x8B, 0x81}, off::CGUnit_C::fields::m_mountModel) && With(0x006E6F8A, {0x8B, 0x81}, off::CGObject_C::fields::m_worldModel),
              "CGUnit_C::GetObjectModel: the mount's model +0x98C, else the unit's +0xB4");
        // The virtual slots 11 and 13 of a player are the unit's place and facing.
        uint32_t found = 0;
        for (uintptr_t at = 0x009DE000; at < 0x00AB0000; at += 4)
        {
            const uint32_t* slots = reinterpret_cast<const uint32_t*>(at);
            found += slots[11] == off::CGUnit_C::GetPosition && slots[13] == off::CGUnit_C::GetFacing ? 1 : 0;
        }
        std::printf("     %u tables with CGUnit_C::GetPosition at 11 and GetFacing at 13\n", found);
        Check(found >= 2, "a unit's and a player's virtual slots: 11 its place, 13 its facing, not the drawn body's");
    }
}

int main(int argc, char** argv)
{
    const char* exe = wxl::stock::ExePath(argc, argv);
    if (!exe)
    {
        std::printf("no client image (argument or WXL_WOW_EXE): skipped\n");
        return wxl::stock::kSkipped;
    }
    std::string why;
    if (!wxl::stock::Map(exe, why))
    {
        std::printf("cannot lay %s: %s\n", exe, why.c_str());
        return 1;
    }
    Place();
    Lights();
    Models();
    SceneryModels();
    Character();
    return wxl::stock::Result();
}
