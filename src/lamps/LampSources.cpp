// SPDX-License-Identifier: GPL-3.0-or-later
// The lists of lamps told to the renderer (see LampSources.hpp).

#include "lamps/LampSources.hpp"

#include <wxl/GxLamps.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <numbers>
#include <numeric>

namespace scene::lamps
{
    namespace
    {
        constexpr float kQuarterTurn = std::numbers::pi_v<float> * 0.5f;

        bool Held(float value) { return std::fabs(value) <= WXL_GX_LAMPS_MAX_VALUE; } // false for one that is no number
        bool Held(const float (&v)[3]) { return Held(v[0]) && Held(v[1]) && Held(v[2]); }

        void SetColour(WXL_GxLamp& lamp, const Vec3& colour)
        {
            lamp.colour[0] = colour.x, lamp.colour[1] = colour.y, lamp.colour[2] = colour.z;
        }

        /// The lamp of light `i` of the map's file.
        WXL_GxLamp LampOfMap(const Pool& pool, uint32_t i)
        {
            const SceneLight& light = pool.lights[i];
            const float end = pool.ends[i];
            // A start that is not under the end is read as 0, as for the light's own terms (Attenuate).
            const float start = pool.starts[i] > 0.0f && pool.starts[i] < end ? pool.starts[i] : 0.0f;
            const float place[3] = {light.position.x, light.position.y, light.position.z};
            const float colour[3] = {light.colour.x, light.colour.y, light.colour.z};
            if (!pool.spot[i])
                return wxl::GxLamps::Lamp(place, colour, start, end);
            const maplight::Cone& cone = pool.cones[i];
            const float direction[3] = {cone.direction.x, cone.direction.y, cone.direction.z};
            const float outer = std::min(std::acos(std::clamp(cone.cosOuter, -1.0f, 1.0f)), kQuarterTurn);
            const float inner = std::min(std::acos(std::clamp(cone.cosInner, -1.0f, 1.0f)), outer);
            // The file has no power of the edge: 1.
            return wxl::GxLamps::Cone(place, colour, start, end, direction, inner, outer, 1.0f);
        }
    }

    bool Fits(const WXL_GxLamp& lamp)
    {
        if (!Held(lamp.place) || !Held(lamp.colour) || !Held(lamp.start) || !Held(lamp.end) || !Held(lamp.bearerPlace) || !Held(lamp.bearerReach))
            return false;
        if (lamp.colour[0] < 0.0f || lamp.colour[1] < 0.0f || lamp.colour[2] < 0.0f || !(lamp.end > 0.0f) || lamp.start < 0.0f ||
            lamp.start > lamp.end || lamp.bearerReach < 0.0f)
            return false;
        if (!(lamp.flags & WXL_GX_LAMP_CONE))
            return true;
        const float* d = lamp.direction;
        const float length2 = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
        return std::fabs(length2 - 1.0f) < 1e-3f && lamp.innerAngle >= 0.0f && lamp.innerAngle <= lamp.outerAngle && lamp.outerAngle > 0.0f &&
               lamp.outerAngle <= kQuarterTurn && lamp.edgePower > 0.0f && Held(lamp.edgePower);
    }

    MapLamps::MapLamps()
    {
        m_index.reserve(WXL_GX_LAMPS_MAX_LAMPS);
        m_lamps.reserve(WXL_GX_LAMPS_MAX_LAMPS);
    }

    void MapLamps::Choose(const Pool& pool, const Vec3& camera)
    {
        const size_t count = std::min<size_t>(m_order.size(), WXL_GX_LAMPS_MAX_LAMPS);
        if (count < m_order.size())
        {
            std::nth_element(m_order.begin(), m_order.begin() + static_cast<ptrdiff_t>(count), m_order.end(), [&](uint32_t a, uint32_t b) {
                return Distance2(pool.lights[a].position, camera) < Distance2(pool.lights[b].position, camera);
            });
            std::sort(m_order.begin(), m_order.begin() + static_cast<ptrdiff_t>(count)); // the file's order: the list of a still set stays
        }
        m_index.clear();
        m_lamps.clear();
        for (size_t i = 0; i < count; ++i)
        {
            const WXL_GxLamp lamp = LampOfMap(pool, m_order[i]);
            if (!Fits(lamp))
                continue;
            m_index.push_back(m_order[i]);
            m_lamps.push_back(lamp);
        }
        m_camera = camera;
    }

    List MapLamps::Make(const Pool* pool, uint32_t generation, uint32_t colours, const Vec3& camera)
    {
        if (!pool)
        {
            m_pool = nullptr;
            return {};
        }
        if (pool != m_pool || generation != m_generation)
        {
            m_order.resize(pool->Size());
            std::iota(m_order.begin(), m_order.end(), 0u);
            Choose(*pool, camera);
        }
        else if (m_order.size() > WXL_GX_LAMPS_MAX_LAMPS && Distance2(camera, m_camera) > kMoved * kMoved)
            Choose(*pool, camera);
        else if (colours != m_colours)
            for (size_t i = 0; i < m_lamps.size(); ++i)
                SetColour(m_lamps[i], pool->lights[m_index[i]].colour);
        m_pool = pool;
        m_generation = generation;
        m_colours = colours;
        return {m_lamps.data(), static_cast<uint32_t>(m_lamps.size())};
    }

    void Gather(const SceneLight* const* heads, uint32_t stamp, std::vector<const SceneLight*>& lights)
    {
        lights.clear();
        if (!heads)
            return;
        for (size_t i = 0; i < kGridHeads; ++i)
            for (const SceneLight* light = heads[i]; light; light = light->next)
            {
                if (!light->scene || light->stamp != stamp || !light->visible || light->type != 1)
                    continue;
                if (lights.size() == kGatheredMost)
                    return;
                lights.push_back(light);
            }
    }

    bool IsScenery(const void* entity)
    {
        if (!entity)
            return false;
        const uint8_t* bytes = static_cast<const uint8_t*>(entity);
        return (bytes[0x08] & 0x40) && !(bytes[0x7C] & 0x10);
    }

    void Scenery::Add(uint32_t stamp, const SceneLight* first, uint32_t count, size_t stride)
    {
        if (stamp != m_stamp)
        {
            m_lights.clear();
            m_stamp = stamp;
        }
        for (uint32_t i = 0; i < count; ++i)
            m_lights.push_back(reinterpret_cast<const SceneLight*>(reinterpret_cast<const uint8_t*>(first) + i * stride));
    }

    void Scenery::TakeOut(uint32_t stamp, std::vector<const SceneLight*>& lights)
    {
        if (stamp != m_stamp || m_lights.empty() || lights.empty())
            return;
        std::sort(m_lights.begin(), m_lights.end(), std::less<>());
        std::erase_if(lights, [&](const SceneLight* l) { return std::binary_search(m_lights.begin(), m_lights.end(), l, std::less<>()); });
    }

    ModelLamps::ModelLamps() : m_kept(1024) { m_lamps.reserve(WXL_GX_LAMPS_MAX_LAMPS); }

    const ModelLamps::Kept& ModelLamps::Of(const SceneLight& light)
    {
        const float key[6] = {light.colour.x, light.colour.y, light.colour.z, light.constant, light.linear, light.quadratic};
        uint32_t words[6];
        std::memcpy(words, key, sizeof words);
        uint32_t hash = 2166136261u;
        for (uint32_t w : words)
            hash = (hash ^ w) * 16777619u;
        Kept& kept = m_kept[(hash ^ (hash >> 15)) % m_kept.size()];
        if (kept.made && std::memcmp(kept.key, key, sizeof key) == 0)
            return kept;
        std::memcpy(kept.key, key, sizeof key);
        kept.made = true;
        const float strength = std::max({key[0], key[1], key[2]});
        kept.shines = FitOf({strength, light.constant, light.linear, light.quadratic}, kept.fit);
        for (int i = 0; i < 3; ++i)
            kept.colour[i] = kept.shines ? Linear(key[i] / strength) : 0.0f;
        return kept;
    }

    List ModelLamps::Make(std::vector<const SceneLight*>& lights, const Vec3& camera)
    {
        m_lamps.clear();
        const size_t count = std::min(lights.size(), kLights);
        if (count < lights.size())
            std::nth_element(lights.begin(), lights.begin() + static_cast<ptrdiff_t>(count), lights.end(),
                             [&](const SceneLight* a, const SceneLight* b) { return Distance2(a->position, camera) < Distance2(b->position, camera); });
        for (size_t i = 0; i < count; ++i)
        {
            const SceneLight& light = *lights[i];
            const Kept& kept = Of(light);
            if (!kept.shines)
                continue;
            const float place[3] = {light.position.x, light.position.y, light.position.z};
            for (uint32_t k = 0; k < kLampsOfALight; ++k)
            {
                const float weight = kept.fit.weight[k];
                if (!(weight > 0.0f))
                    continue;
                const float colour[3] = {kept.colour[0] * weight, kept.colour[1] * weight, kept.colour[2] * weight};
                const WXL_GxLamp lamp = wxl::GxLamps::Lamp(place, colour, kept.fit.start, kept.fit.end[k]);
                if (Fits(lamp))
                    m_lamps.push_back(lamp);
            }
        }
        return {m_lamps.data(), static_cast<uint32_t>(m_lamps.size())};
    }

    void Ball::Add(const Vec3& centre, float radius)
    {
        if (!(radius > 0.0f) || !Held(centre.x) || !Held(centre.y) || !Held(centre.z) || !Held(radius))
            return;
        if (!(reach > 0.0f))
        {
            middle = centre;
            reach = radius;
            return;
        }
        const float apart = std::sqrt(Distance2(middle, centre));
        if (apart + radius <= reach)
            return;
        if (apart + reach <= radius)
        {
            middle = centre;
            reach = radius;
            return;
        }
        const float both = (apart + reach + radius) * 0.5f;
        const float along = (both - reach) / apart;
        middle = {middle.x + (centre.x - middle.x) * along, middle.y + (centre.y - middle.y) * along, middle.z + (centre.z - middle.z) * along};
        reach = both;
    }

    void Box::Add(const Box& other)
    {
        if (other.Empty())
            return;
        if (Empty())
        {
            *this = other;
            return;
        }
        least = {std::min(least.x, other.least.x), std::min(least.y, other.least.y), std::min(least.z, other.least.z)};
        most = {std::max(most.x, other.most.x), std::max(most.y, other.most.y), std::max(most.z, other.most.z)};
    }

    void AddBox(Ball& ball, const Box& box, const float (&toView)[16], const float (&toWorld)[16])
    {
        if (box.Empty())
            return;
        const auto after = [](const Vec3& p, const float (&m)[16]) {
            return Vec3{p.x * m[0] + p.y * m[4] + p.z * m[8] + m[12], p.x * m[1] + p.y * m[5] + p.z * m[9] + m[13],
                        p.x * m[2] + p.y * m[6] + p.z * m[10] + m[14]};
        };
        const auto growth = [](const float (&m)[16]) {
            float most = 0.0f;
            for (int row = 0; row < 12; row += 4)
                most = std::max(most, m[row] * m[row] + m[row + 1] * m[row + 1] + m[row + 2] * m[row + 2]);
            return std::sqrt(most);
        };
        const Vec3 middle = {(box.least.x + box.most.x) * 0.5f, (box.least.y + box.most.y) * 0.5f, (box.least.z + box.most.z) * 0.5f};
        ball.Add(after(after(middle, toView), toWorld), std::sqrt(Distance2(box.least, box.most)) * 0.5f * growth(toView) * growth(toWorld));
    }

    WXL_GxLamp LampOf(const Carrier& carrier)
    {
        constexpr float kAhead = 1.15f, kAbove = 3.2f, kWhole = 3.0f, kEnd = 9.0f;
        const float place[3] = {carrier.feet.x + kAhead * std::cos(carrier.facing), carrier.feet.y + kAhead * std::sin(carrier.facing),
                                carrier.feet.z + kAbove};
        const float white[3] = {1.0f, 1.0f, 1.0f};
        const WXL_GxLamp lamp = wxl::GxLamps::Lamp(place, white, kWhole, kEnd);
        if (!(carrier.drawn.reach > 0.0f))
            return lamp;
        const float middle[3] = {carrier.drawn.middle.x, carrier.drawn.middle.y, carrier.drawn.middle.z};
        return wxl::GxLamps::CarriedBy(lamp, middle, carrier.drawn.reach);
    }
}
