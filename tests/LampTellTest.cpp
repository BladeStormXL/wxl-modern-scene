// SPDX-License-Identifier: GPL-3.0-or-later
// What is told to the renderer through wxl.gxlamps (src/lamps), on a made-up service that keeps what it is told and on made-up
// lights: the map's lamps, the models' without the map's, the character's, a new session, a refused list, a list that comes too
// early, a map left. The time of made-up lists of 113 and 1,024 lamps is printed.

#include "Check.hpp"
#include "MapLightTestSupport.hpp"

#include "lamps/LampTeller.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <new>
#include <numbers>
#include <vector>

namespace
{
    size_t g_allocations = 0;
}

void* operator new(size_t size)
{
    ++g_allocations;
    if (void* p = std::malloc(size ? size : 1))
        return p;
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, size_t) noexcept { std::free(p); }

namespace
{
    using namespace scene::lamps;
    namespace maplight = scene::maplight;
    using check::Check;
    using maplighttest::Near;
    using maplighttest::Point;
    using maplighttest::Spot;

    constexpr float kPi = std::numbers::pi_v<float>;

    /// The renderer.
    struct Renderer
    {
        uint32_t available = 1, session = 1, answer = WXL_GX_LAMPS_OK;
        bool keeps = true;
        uint32_t calls = 0, asked = 0;
        std::vector<WXL_GxLamp> lists[WXL_GX_LAMPS_MAX_SOURCES];
        uint32_t told[WXL_GX_LAMPS_MAX_SOURCES] = {};
    } g_renderer;

    uint32_t __cdecl Available()
    {
        ++g_renderer.asked;
        return g_renderer.available;
    }
    uint32_t __cdecl Session() { return g_renderer.session; }
    uint32_t __cdecl TellSource(uint32_t source, const WXL_GxLamp* lamps, uint32_t bytes, uint32_t count)
    {
        ++g_renderer.calls;
        if (source >= WXL_GX_LAMPS_MAX_SOURCES || bytes != sizeof(WXL_GxLamp) || count > WXL_GX_LAMPS_MAX_LAMPS || (count && !lamps))
            return WXL_GX_LAMPS_INVALID;
        ++g_renderer.told[source];
        if (g_renderer.answer == WXL_GX_LAMPS_OK && g_renderer.keeps)
            g_renderer.lists[source].assign(lamps, lamps + count);
        return g_renderer.answer;
    }
    const char* __cdecl LastError() { return "a made-up reason"; }

    const WXL_GxLampsApi g_api = {sizeof(WXL_GxLampsApi), WXL_GX_LAMPS_API_VERSION, &Available, &Session, &TellSource, &LastError};

    const std::vector<WXL_GxLamp>& MapList() { return g_renderer.lists[WXL_GX_LAMPS_SOURCE_MAP]; }
    const std::vector<WXL_GxLamp>& ModelList() { return g_renderer.lists[WXL_GX_LAMPS_SOURCE_MODELS]; }
    const std::vector<WXL_GxLamp>& CharacterList() { return g_renderer.lists[WXL_GX_LAMPS_SOURCE_CHARACTER]; }

    /// The world scene's lights.
    struct Lights
    {
        std::vector<SceneLight*> heads = std::vector<SceneLight*>(kGridHeads, nullptr);
        std::vector<std::unique_ptr<SceneLight>> own;
        uint32_t stamp = 7;
        int scene = 0;
        mutable Scenery scenery;

        /// Put in its square as the client does.
        void Link(SceneLight* l)
        {
            const auto square = [](float v) { return static_cast<size_t>(static_cast<int>(std::floor(v * 0.05f)) & 63); };
            SceneLight*& head = heads[square(l->position.y) * 64 + square(l->position.x)];
            l->next = head;
            head = l;
        }
        SceneLight* Add(const Vec3& place, const Vec3& colour, float constant = 0.0f, float linear = 0.7f, float quadratic = 0.03f)
        {
            own.push_back(std::make_unique<SceneLight>());
            SceneLight* l = own.back().get();
            *l = {};
            l->scene = &scene, l->stamp = stamp, l->type = 1, l->visible = 1;
            l->position = place, l->colour = colour;
            l->constant = constant, l->linear = linear, l->quadratic = quadratic;
            Link(l);
            return l;
        }
        Frame Of() const
        {
            Frame f;
            f.heads = heads.data();
            f.stamp = stamp;
            f.scenery = &scenery;
            return f;
        }
    };

    std::unique_ptr<Pool> PoolOf(const maplight::File& file) { return maplight::MakePool(maplight::MakePlan(file)); }

    bool Tell(Lamps& lamps, const Frame& frame)
    {
        if (!lamps.Ready(&g_api))
            return false;
        lamps.Tell(&g_api, frame);
        return true;
    }

    bool AllFit(const std::vector<WXL_GxLamp>& list) { return std::all_of(list.begin(), list.end(), [](const WXL_GxLamp& l) { return Fits(l); }); }

    void Map()
    {
        g_renderer = {};
        std::vector<maplight::Record> points, spots;
        for (uint32_t i = 0; i < 40; ++i)
            points.push_back(Point(i, 10.0f * static_cast<float>(i), -5.0f, 2.0f, 1.0f, 12.0f, 2.0f));
        points[3].attenuationStart = 20.0f; // past its end
        spots.push_back(Spot(100, 1.0f, 2.0f, 15.0f, 30.0f));
        spots.push_back(Spot(101, 5.0f, 2.0f, 15.0f, 30.0f));
        spots[1].innerAngle = 1.0f, spots[1].outerAngle = 4.5f; // wider than half of all sides
        const auto pool = PoolOf(maplighttest::MakeFile(points, spots));
        auto lamps = std::make_unique<Lamps>();
        Frame frame;
        frame.map = pool.get(), frame.generation = 1, frame.colours = 1;
        Tell(*lamps, frame);
        bool once = MapList().size() == 42;
        for (uint32_t i = 0; once && i < 40; ++i)
            once = std::count_if(MapList().begin(), MapList().end(), [&](const WXL_GxLamp& l) { return l.place[0] == 10.0f * static_cast<float>(i) && l.place[1] == -5.0f; }) == 1;
        Check(once && AllFit(MapList()), "every light of the map's file is told once, and keeps the rules of the service");
        const WXL_GxLamp& first = MapList()[1];
        Check(first.flags == 0 && Near(first.colour[0], 2.0f) && Near(first.colour[1], 2.0f * 200.0f / 255.0f) && Near(first.colour[2], 2.0f * 100.0f / 255.0f) &&
                  first.start == 1.0f && first.end == 12.0f && first.bearerReach == 0.0f,
              "a point: the file's colour times its strength, no power taken, its start and its end");
        Check(MapList()[3].start == 0.0f && MapList()[3].end == 12.0f, "a start past the end is read as 0");
        const WXL_GxLamp& spot = MapList()[40];
        Check(spot.flags == WXL_GX_LAMP_CONE && Near(spot.direction[2], -1.0f) && Near(spot.innerAngle, kPi / 8.0f, 1e-3f) &&
                  Near(spot.outerAngle, kPi / 4.0f, 1e-3f) && spot.edgePower == 1.0f,
              "a spot: down, half of the file's openings from its axis, an even edge");
        Check(MapList()[41].outerAngle <= kPi / 2.0f && Near(MapList()[41].outerAngle, kPi / 2.0f), "a spot wider than a quarter of a turn is held to it");

        pool->lights[1].colour = {0.5f, 0.25f, 0.125f}; // the frame's flicker, written by the state
        frame.colours = 2;
        Tell(*lamps, frame);
        Check(MapList()[1].colour[0] == 0.5f && MapList()[1].colour[2] == 0.125f && MapList().size() == 42, "the colours of the frame are followed");

        const uint32_t before = g_renderer.calls;
        Tell(*lamps, frame);
        Check(g_renderer.calls == before, "a frame like the last one sends nothing");

        points.clear();
        for (uint32_t i = 0; i < 3000; ++i)
            points.push_back(Point(i, static_cast<float>(i), 0.0f, 0.0f, 1.0f, 5.0f));
        const auto large = PoolOf(maplighttest::MakeFile(points));
        frame.map = large.get(), frame.generation = 2, frame.camera = {2000.0f, 0.0f, 0.0f};
        Tell(*lamps, frame);
        const auto [low, high] = std::minmax_element(MapList().begin(), MapList().end(), [](const WXL_GxLamp& a, const WXL_GxLamp& b) { return a.place[0] < b.place[0]; });
        Check(MapList().size() == 1024 && low->place[0] >= 1488.0f && high->place[0] <= 2512.0f, "a map with more than 1,024 gives the nearest");
        frame.camera = {100.0f, 0.0f, 0.0f};
        Tell(*lamps, frame);
        Check(MapList().size() == 1024 && std::any_of(MapList().begin(), MapList().end(), [](const WXL_GxLamp& l) { return l.place[0] == 100.0f; }),
              "and others once the camera has gone away");

        frame.map = nullptr, frame.generation = 3;
        Tell(*lamps, frame);
        Check(MapList().empty(), "a map without a light file has none");
    }

    void Models()
    {
        g_renderer = {};
        auto lamps = std::make_unique<Lamps>();
        Lights lights;
        lights.Add({10.0f, 20.0f, 3.0f}, {1.0f, 0.5f, 0.25f});
        Tell(*lamps, lights.Of());
        const auto& list = ModelList();
        bool place = !list.empty() && list.size() <= 3 && AllFit(list);
        float sum[3] = {};
        for (const WXL_GxLamp& l : list)
        {
            place = place && l.place[0] == 10.0f && l.place[1] == 20.0f && l.place[2] == 3.0f && l.flags == 0 && l.end <= kFarthest;
            for (int c = 0; c < 3; ++c)
                sum[c] += l.colour[c];
        }
        Check(place, "a model's light becomes at most three lamps in its place");
        Check(Near(sum[0], 1.0f) && Near(sum[1], std::pow(0.5f, 2.2f), 1e-3f) && Near(sum[2], std::pow(0.25f, 2.2f), 1e-3f), "their colours add to the light's, brought to linear light");
        // At 5 yards the client shows 1 / (0.7 * 5 + 0.03 * 25) of it.
        float given = 0.0f;
        for (const WXL_GxLamp& l : list)
        {
            const float left = 1.0f - std::clamp((5.0f - l.start) / (l.end - l.start), 0.0f, 1.0f);
            given += l.colour[0] * left * left;
        }
        Check(std::fabs(std::pow(given, 1.0f / 2.2f) - 1.0f / 4.25f) < 0.045f, "and light as the client does at 5 yards");

        const size_t alone = list.size();
        lights.Add({-200.0f, 45.0f, 3.0f}, {1.0f, 1.0f, 1.0f})->visible = 0;
        lights.Add({30.0f, 45.0f, 3.0f}, {1.0f, 1.0f, 1.0f})->stamp = lights.stamp - 1;
        lights.Add({30.0f, 45.0f, 3.0f}, {1.0f, 1.0f, 1.0f})->type = 0;
        lights.Add({30.0f, 45.0f, 3.0f}, {0.0f, 0.0f, 0.0f});
        lights.Add({30.0f, 45.0f, std::nanf("")}, {1.0f, 1.0f, 1.0f});
        Tell(*lamps, lights.Of());
        Check(ModelList().size() == alone, "left out: a light switched off, one of a model not animated in the frame, a sun, a black one, one without a place");

        // The lights this extension makes for the map's file are in the same layout and have no scene.
        const auto pool = PoolOf(maplighttest::MakeFile({Point(1, 10.0f, 20.0f, 3.0f, 1.0f, 12.0f), Point(2, 11.0f, 20.0f, 3.0f, 1.0f, 12.0f)}));
        for (size_t i = 0; i < pool->Size(); ++i)
        {
            pool->lights[i].stamp = lights.stamp;
            lights.Link(&pool->lights[i]);
        }
        Frame frame = lights.Of();
        frame.map = pool.get(), frame.generation = 1, frame.colours = 1;
        Tell(*lamps, frame);
        Check(ModelList().size() == alone && MapList().size() == 2, "the map's own lights are in the map's list alone, even among the scene's");

        Lights many;
        for (int i = 0; i < 1000; ++i)
            many.Add({static_cast<float>(i), 0.0f, 0.0f}, {1.0f, 0.9f, 0.8f});
        frame = many.Of();
        frame.camera = {500.0f, 0.0f, 0.0f};
        Tell(*lamps, frame);
        Check(!ModelList().empty() && ModelList().size() <= 1024 && AllFit(ModelList()) &&
                  std::all_of(ModelList().begin(), ModelList().end(), [](const WXL_GxLamp& l) { return std::fabs(l.place[0] - 500.0f) <= 171.0f; }),
              "more lights than a source has room for: the nearest");

        frame.heads = nullptr;
        Tell(*lamps, frame);
        Check(ModelList().empty(), "a scene without lights has none");
    }

    /// The lights of the scenery's models on a map with a light file and on others.
    void SceneryModels()
    {
        g_renderer = {};
        // An entity of the map: its type at +0x08, its flags at +0x7C.
        uint8_t entity[0x80] = {};
        const auto is = [&](uint8_t type, uint8_t flags) {
            entity[0x08] = type, entity[0x7C] = flags;
            return IsScenery(entity);
        };
        Check(is(0x41, 0x00) && is(0x41, 0xEF), "a doodad of the map or of a building is scenery");
        Check(!is(0x41, 0x10) && !is(0x21, 0x00) && !IsScenery(nullptr), "an object of the world, a unit and a model of no entity are not");

        // A model of the scenery with two lights as the client keeps them, 0xD4 bytes apart; a torch in a hand; a spell.
        constexpr size_t kStride = 0xD4;
        alignas(SceneLight) uint8_t lamp[2 * kStride] = {};
        const auto light = [&](size_t i) { return reinterpret_cast<SceneLight*>(lamp + i * kStride); };
        Lights lights;
        const SceneLight* torch = lights.Add({10.0f, 0.0f, 2.0f}, {1.0f, 0.6f, 0.3f});
        const SceneLight* spell = lights.Add({30.0f, 0.0f, 2.0f}, {0.3f, 0.6f, 1.0f});
        for (size_t i = 0; i < 2; ++i)
        {
            *light(i) = *torch;
            light(i)->position = {-50.0f - 10.0f * static_cast<float>(i), 0.0f, 5.0f};
            lights.Link(light(i));
        }
        const auto told = [&](const Vec3& place) {
            return std::any_of(ModelList().begin(), ModelList().end(), [&](const WXL_GxLamp& l) { return l.place[0] == place.x; });
        };
        const auto rest = [&] { return told(torch->position) && told(spell->position); };
        const auto scenery = [&] { return told(light(0)->position) || told(light(1)->position); };
        const auto both = [&] { return told(light(0)->position) && told(light(1)->position); };

        auto lamps = std::make_unique<Lamps>();
        lights.scenery.Add(lights.stamp, light(0), 2, kStride);
        Frame frame = lights.Of();
        Tell(*lamps, frame);
        Check(rest() && both(), "a map without a light file: every model's lights are told, the scenery's too");

        const auto pool = PoolOf(maplighttest::MakeFile({Point(1, -50.0f, 0.0f, 5.0f, 1.0f, 12.0f)}));
        frame.map = pool.get(), frame.generation = 1, frame.colours = 1;
        Tell(*lamps, frame);
        Check(rest() && !scenery() && MapList().size() == 1, "a map with one: the scenery's are left out, a unit's and a spell's stay");

        // The next frame: nothing of the scenery is noted in it (it went out of view), then one more light than before.
        ++lights.stamp;
        for (const auto& l : lights.own)
            l->stamp = lights.stamp;
        frame = lights.Of(), frame.map = pool.get(), frame.generation = 1, frame.colours = 1;
        Tell(*lamps, frame);
        Check(rest() && !scenery(), "a scenery out of view: the others stay");
        lights.scenery.Add(lights.stamp, spell, 1, kStride);
        Tell(*lamps, frame);
        Check(told(torch->position) && !told(spell->position), "what was noted in an earlier frame is forgotten");

        frame.scenery = nullptr;
        Tell(*lamps, frame);
        Check(ModelList().empty() && MapList().size() == 1, "a map with a light file whose scenery cannot be told apart: no model's light");
        frame.map = nullptr;
        Tell(*lamps, frame);
        Check(rest(), "without a light file they are told all the same");

        // A light file without a light makes no lights: the map is as one without a file.
        const auto none = PoolOf(maplighttest::MakeFile({}));
        frame = lights.Of(), frame.map = none.get(), frame.generation = 2;
        lights.scenery.Add(lights.stamp, torch, 1, kStride);
        Tell(*lamps, frame);
        Check(!none && rest() && MapList().empty(), "a light file without a light: every model's lights are told");
    }

    void Character()
    {
        g_renderer = {};
        auto lamps = std::make_unique<Lamps>();
        // The client's matrices, a point on the left: a view turned a quarter around z and away from the world, and its way back.
        const float toView[16] = {0, 1, 0, 0, -1, 0, 0, 0, 0, 0, 1, 0, 5, 6, 7, 0};
        const float back[16] = {0, -1, 0, 0, 1, 0, 0, 0, 0, 0, 1, 0, 100 - 6, 200 + 5, 10 - 7, 0};
        const Box body = {{-0.5f, -0.5f, 0.0f}, {0.5f, 0.5f, 2.0f}};
        Carrier walks;
        walks.feet = {100.0f, 200.0f, 10.0f};
        walks.facing = kPi / 2.0f;
        AddBox(walks.drawn, body, toView, back);
        Check(Near(walks.drawn.middle.x, 100.0f) && Near(walks.drawn.middle.y, 200.0f) && Near(walks.drawn.middle.z, 11.0f) &&
                  Near(walks.drawn.reach, std::sqrt(1.5f)),
              "the ball around a body: its box brought to the world by the client's two matrices");
        Frame frame;
        frame.character = &walks;
        Tell(*lamps, frame);
        Check(CharacterList().size() == 1 && AllFit(CharacterList()), "a character has one lamp");
        const WXL_GxLamp lamp = CharacterList().empty() ? WXL_GxLamp{} : CharacterList()[0];
        Check(Near(lamp.place[0], 100.0f) && Near(lamp.place[1], 201.15f) && Near(lamp.place[2], 13.2f) && lamp.colour[0] == 1.0f && lamp.colour[1] == 1.0f &&
                  lamp.colour[2] == 1.0f && lamp.start == 3.0f && lamp.end == 9.0f && lamp.flags == 0,
              "1.15 yards ahead of where it faces, 3.2 above its feet, white, whole to 3 yards and nothing from 9");
        Check(lamp.bearerReach == walks.drawn.reach && lamp.bearerPlace[2] == walks.drawn.middle.z, "it does not light its bearer");

        // On a mount twice the size, the body higher and a sword to its side.
        Carrier rides = walks;
        rides.drawn = {};
        float larger[16];
        for (int i = 0; i < 16; ++i)
            larger[i] = toView[i] * (i < 12 ? 2.0f : 1.0f);
        const float higher[16] = {0, 1, 0, 0, -1, 0, 0, 0, 0, 0, 1, 0, 5, 6, 9, 0};
        const Box mount = {{-1.3f, -0.5f, 0.0f}, {1.3f, 0.5f, 1.3f}}, sword = {{0.0f, 0.9f, 1.0f}, {0.1f, 1.0f, 2.4f}};
        AddBox(rides.drawn, mount, larger, back);
        const float under = rides.drawn.reach;
        AddBox(rides.drawn, body, higher, back);
        AddBox(rides.drawn, sword, higher, back);
        bool holds = rides.drawn.reach > under;
        for (int corner = 0; corner < 8; ++corner)
        {
            const auto inside = [&](const Box& box, float scale, float up) {
                // In the world: x of the model stays x, y stays y (the two quarter turns undo each other).
                const float x = 100.0f + scale * (corner & 1 ? box.most.x : box.least.x), y = 200.0f + scale * (corner & 2 ? box.most.y : box.least.y);
                const float z = 10.0f + up + scale * (corner & 4 ? box.most.z : box.least.z);
                const Vec3& m = rides.drawn.middle;
                return std::sqrt((x - m.x) * (x - m.x) + (y - m.y) * (y - m.y) + (z - m.z) * (z - m.z)) <= rides.drawn.reach + 1e-3f;
            };
            holds = holds && inside(mount, 2.0f, 0.0f) && inside(body, 1.0f, 2.0f) && inside(sword, 1.0f, 2.0f);
        }
        frame.character = &rides;
        Tell(*lamps, frame);
        Check(holds && CharacterList().size() == 1 && CharacterList()[0].bearerReach == rides.drawn.reach && CharacterList()[0].place[2] == lamp.place[2],
              "on a mount the ball holds the mount, the rider and what it carries; the lamp stays 3.2 yards above the feet");

        Carrier unseen = walks; // through its own eyes: nothing of it is drawn
        unseen.drawn = {};
        frame.character = &unseen;
        Tell(*lamps, frame);
        Check(CharacterList().size() == 1 && CharacterList()[0].bearerReach == 0.0f, "a character that is not drawn has its lamp and no ball");

        walks.feet = {-4000.0f, 900.0f, 60.0f}; // on another map
        frame.character = &walks;
        Tell(*lamps, frame);
        Check(CharacterList().size() == 1 && Near(CharacterList()[0].place[1], 901.15f), "on another map the lamp is where the character is");

        frame.character = nullptr;
        Tell(*lamps, frame);
        Check(CharacterList().empty(), "no character in the world, no lamp");
    }

    void Service()
    {
        g_renderer = {};
        auto lamps = std::make_unique<Lamps>();
        Lights lights;
        lights.Add({0.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f});
        const auto pool = PoolOf(maplighttest::MakeFile({Point(1, 1.0f, 0.0f, 0.0f, 1.0f, 12.0f)}));
        Carrier walks;
        Frame frame = lights.Of();
        frame.map = pool.get(), frame.generation = 1, frame.colours = 1;
        frame.character = &walks;

        Check(!lamps->Ready(nullptr), "no service: nothing");
        g_renderer.available = 0;
        Check(!Tell(*lamps, frame) && g_renderer.calls == 0 && g_renderer.asked == 1, "a renderer without lamps: one question and nothing else");
        g_renderer.available = 1;

        g_renderer.answer = WXL_GX_LAMPS_LATER;
        Tell(*lamps, frame);
        Check(g_renderer.calls == 3 && MapList().empty(), "too early: nothing is taken");
        g_renderer.answer = WXL_GX_LAMPS_OK;
        Tell(*lamps, frame);
        Check(g_renderer.calls == 6 && MapList().size() == 1 && !ModelList().empty() && CharacterList().size() == 1, "all is told again in the next frame");

        Tell(*lamps, frame);
        Check(g_renderer.calls == 6, "and not once more while nothing changes");
        for (auto& l : g_renderer.lists)
            l.clear();
        g_renderer.session = 2;
        Tell(*lamps, frame);
        Check(g_renderer.calls == 9 && MapList().size() == 1 && !ModelList().empty() && CharacterList().size() == 1, "a new session: all is told again");

        g_renderer.answer = WXL_GX_LAMPS_INVALID;
        walks.feet = {5.0f, 5.0f, 5.0f};
        Tell(*lamps, frame);
        Check(g_renderer.calls == 10, "one list changed, one is sent");
        const std::string why = lamps->Told().TakeRefusal();
        Check(why.find("source 3") != std::string::npos && why.find("a made-up reason") != std::string::npos, "a refusal says which source and why");
        Tell(*lamps, frame);
        Check(g_renderer.calls == 10 && lamps->Told().TakeRefusal().empty(), "a refused list is not sent again");
        walks.feet = {6.0f, 5.0f, 5.0f};
        Tell(*lamps, frame);
        Check(g_renderer.calls == 11 && lamps->Told().TakeRefusal().empty(), "another one is; the log is told once");
        g_renderer.answer = WXL_GX_LAMPS_OK;

        const Teller::Minute minute = lamps->Told().TakeMinute();
        Check(minute.frames == 7 && minute.lamps[0] == 7 && minute.lamps[2] == 7 && minute.sent == 11 && minute.late == 3 && minute.refused == 2 &&
                  lamps->Told().Counts().frames == 0,
              "the minute's counts");

        lamps->Leave(&g_api);
        Check(MapList().empty() && ModelList().empty() && CharacterList().empty(), "the world left: every list is emptied");
        frame.generation = 2;
        Tell(*lamps, frame);
        Check(MapList().size() == 1 && CharacterList().size() == 1, "and told again on the next map");
        g_renderer.answer = WXL_GX_LAMPS_NOT_IN_FRAME;
        lamps->Leave(&g_api);
        g_renderer.answer = WXL_GX_LAMPS_OK;
        frame.map = nullptr, frame.heads = nullptr, frame.character = nullptr;
        Tell(*lamps, frame);
        Check(MapList().empty() && ModelList().empty() && CharacterList().empty(), "left outside a frame: the next map's first frame takes their place");
    }

    /// Lists of `count` lamps of the map's file and of `count` lamps of models, the colours of all another at each frame.
    void Time(uint32_t count)
    {
        g_renderer = {};
        g_renderer.keeps = false;
        maplighttest::Random at(count);
        std::vector<maplight::Record> points;
        for (uint32_t i = 0; i < count; ++i)
            points.push_back(Point(i, at(-600.0f, 600.0f), at(-600.0f, 600.0f), at(0.0f, 50.0f), 1.0f, 15.0f));
        const auto pool = PoolOf(maplighttest::MakeFile(points));
        Lights lights;
        for (uint32_t i = 0; i < count / kLampsOfALight; ++i)
            lights.Add({at(-600.0f, 600.0f), at(-600.0f, 600.0f), at(0.0f, 50.0f)}, {at(0.5f, 2.0f), at(0.2f, 1.0f), at(0.1f, 0.5f)});
        Carrier walks;
        auto lamps = std::make_unique<Lamps>();
        Frame frame = lights.Of();
        frame.map = pool.get(), frame.generation = 1, frame.colours = 1;
        frame.character = &walks;
        Tell(*lamps, frame);
        for (const bool moving : {false, true})
        {
            constexpr int kFrames = 2000;
            const size_t allocations = g_allocations;
            const uint32_t sent = g_renderer.calls;
            const auto start = std::chrono::steady_clock::now();
            for (int f = 0; f < kFrames; ++f)
            {
                if (moving)
                {
                    const float flicker = 0.9f + 0.0001f * static_cast<float>(f % 1000);
                    for (size_t i = 0; i < pool->Size(); ++i)
                        pool->lights[i].colour.x = flicker;
                    for (const auto& l : lights.own)
                        l->colour.x = 2.0f + flicker;
                    ++frame.colours;
                    walks.feet.x += 0.1f;
                }
                Tell(*lamps, frame);
            }
            const double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count() / kFrames;
            std::printf("     %u lamps of the map, %u of models: %.1f us a frame, %s\n", count, count / kLampsOfALight * kLampsOfALight, us,
                        moving ? "every colour another at each frame" : "nothing changing");
            Check(g_allocations == allocations, "no allocation in a frame once warm");
            Check((g_renderer.calls - sent) == (moving ? 3u * kFrames : 0u), "the lists sent are those that changed");
        }
    }
}

int main()
{
    Map();
    Models();
    SceneryModels();
    Character();
    Service();
    Time(113);
    Time(1024);
    return check::Finish();
}
