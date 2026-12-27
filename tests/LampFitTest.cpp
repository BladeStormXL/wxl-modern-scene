// SPDX-License-Identifier: GPL-3.0-or-later
// A point light of the client as three lamps (src/lamps/LampFit.hpp) against the client's own curve: over made-up strengths and
// terms, then over the lights of real model files (WXL_LAMP_MODELS, a folder searched for .m2). The error is told twice: in linear
// light, which the lamps add, and as shown (to the power 1/2.2), 1 the most the client shows in both.

#include "Check.hpp"

#include "lamps/LampFit.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <system_error>
#include <vector>

namespace
{
    using namespace scene::lamps;
    using check::Check;

    /// The terms of every model light of the client (CM2Light::CM2Light 0x00834A40).
    Curve Stock(float strength) { return {strength, 0.0f, 0.7f, 0.03f}; }
    /// A light that shows half its strength at `half` yards: 1 / (1 + (d / half)^2).
    Curve Halved(float strength, float half) { return {strength, 1.0f, 0.0f, 1.0f / (half * half)}; }

    /// The light is cut before it has died down.
    bool Cut(const Curve& c) { return DistanceOf(c, kSeen) >= kFarthest; }

    struct Error
    {
        float linearMost = 0.0f, shownMost = 0.0f;
        double linear = 0.0, shown = 0.0;
        uint32_t lights = 0;
        void Add(const Error& e)
        {
            linearMost = std::max(linearMost, e.linearMost), shownMost = std::max(shownMost, e.shownMost);
            linear += e.linear, shown += e.shown;
            lights += e.lights;
        }
        void Tell(const char* of) const
        {
            if (lights)
                std::printf("     %s, %u lights: linear light greatest %.4f mean %.4f; as shown greatest %.4f mean %.4f\n", of, lights, linearMost,
                            linear / lights, shownMost, shown / lights);
        }
    };

    /// Over the light's reach, in even steps.
    Error Compare(const Curve& curve, const Fit& fit)
    {
        constexpr int kSteps = 400;
        Error e;
        e.lights = 1;
        const float reach = fit.end[2];
        for (int i = 0; i <= kSteps; ++i)
        {
            const float d = reach * static_cast<float>(i) / kSteps;
            const float want = Shown(curve, d), have = Given(fit, d);
            const float linear = std::fabs(have - Linear(want)), shown = std::fabs(std::pow(have, 1.0f / 2.2f) - want);
            e.linearMost = std::max(e.linearMost, linear), e.shownMost = std::max(e.shownMost, shown);
            e.linear += linear / (kSteps + 1), e.shown += shown / (kSteps + 1);
        }
        return e;
    }

    /// Nothing of a fit is an edge: it never grows with the distance, ends at 0, and falls at each end as slowly as a square does.
    bool Sound(const Curve& curve, const Fit& fit)
    {
        if (!(fit.start >= 0.0f && fit.start < fit.end[0] && fit.end[0] < fit.end[1] && fit.end[1] < fit.end[2] && fit.end[2] <= kFarthest))
            return false;
        float sum = 0.0f;
        for (float w : fit.weight)
        {
            if (!(w >= 0.0f))
                return false;
            sum += w;
        }
        if (std::fabs(sum - Linear(Shown(curve, 0.0f))) > 1e-5f || Given(fit, fit.end[2]) != 0.0f)
            return false;
        // The shortest way of a lamp is a fiftieth of the whole one or more: a step of a thousandth changes little.
        if (fit.end[0] - fit.start < 0.02f * (fit.end[2] - fit.start))
            return false;
        float before = Given(fit, 0.0f);
        for (int i = 1; i <= 1000; ++i)
        {
            const float now = Given(fit, fit.end[2] * static_cast<float>(i) / 1000.0f);
            if (now > before + 1e-6f || before - now > 0.11f)
                return false;
            before = now;
        }
        return true;
    }

    void MadeUp()
    {
        Error stock, halved;
        bool sound = true, whole = true;
        for (float strength = 0.05f; strength < 30.0f; strength *= 1.07f)
        {
            Fit fit;
            whole = FitOf(Stock(strength), fit) && whole;
            sound = Sound(Stock(strength), fit) && sound;
            if (!Cut(Stock(strength)))
                stock.Add(Compare(Stock(strength), fit));
            for (float half = 0.1f; half < 100.0f; half *= 1.5f)
            {
                const Curve curve = Halved(strength, half);
                whole = FitOf(curve, fit) && whole;
                sound = Sound(curve, fit) && sound;
                if (!Cut(curve) && strength >= 0.4f)
                    halved.Add(Compare(curve, fit));
            }
        }
        stock.Tell("made-up lights of the client's terms");
        halved.Tell("made-up lights halved at a distance");
        Check(whole, "every light that shows has its lamps");
        Check(sound, "the lamps of a light fall without an edge, in all what it shows at its place, and end by 60 yards");
        Check(stock.shownMost < 0.045f && stock.linearMost < 0.09f && stock.linear / stock.lights < 0.012, "the client's terms: 0.045 as shown at most, 0.09 in linear light");
        Check(halved.shownMost < 0.06f && halved.linearMost < 0.09f, "lights halved at a distance: 0.06 as shown at most, 0.09 in linear light");
        Fit fit;
        Check(!FitOf(Stock(0.0f), fit) && !FitOf(Halved(0.02f, 5.0f), fit) && !FitOf(Stock(-1.0f), fit) && !FitOf(Stock(std::nanf("")), fit) &&
                  !FitOf({1.0f, 1.0f, -1.0f, 0.0f}, fit),
              "a light that shows nothing has none, nor have terms that are no light's");
        Check(FitOf({1.0f, 1.0f, 0.0f, 0.0f}, fit) && fit.end[2] == kFarthest && FitOf({1.0f, 0.0f, 1.0f, 0.0f}, fit) && Sound({1.0f, 0.0f, 1.0f, 0.0f}, fit),
              "a light that never falls ends at 60 yards; one without a square term has its lamps");
        // From one strength to the next the lamps move little: a fire that flickers does not jump.
        bool still = true;
        for (float strength = 0.05f; strength < 30.0f; strength *= 1.01f)
            for (const auto make : {+[](float s) { return Stock(s); }, +[](float s) { return Halved(s, 8.0f); }, +[](float s) { return Halved(s, 60.0f); }})
            {
                Fit a, b;
                FitOf(make(strength), a);
                FitOf(make(strength * 1.01f), b);
                for (float d = 0.0f; d < 60.0f; d += 0.5f)
                    still = still && std::fabs(Given(a, d) - Given(b, d)) < 0.07f;
            }
        Check(still, "a hundredth more of strength moves no distance's light by more than 0.07");
    }

    // --- Real files -------------------------------------------------------------------------------------------------------

    struct Model
    {
        std::vector<uint8_t> bytes;
        size_t base = 0;
        template <class T>
        T At(size_t at) const
        {
            T v{};
            if (base + at + sizeof(T) <= bytes.size())
                std::memcpy(&v, bytes.data() + base + at, sizeof(T));
            return v;
        }
        /// The greatest of a track's keys, by its greatest channel; what the client takes without a key is `none`.
        float Greatest(size_t track, uint32_t channels, float none) const
        {
            float most = -1.0f;
            const uint32_t sequences = std::min(At<uint32_t>(track + 12), 4000u), at = At<uint32_t>(track + 16);
            for (uint32_t s = 0; s < sequences; ++s)
            {
                const uint32_t keys = std::min(At<uint32_t>(at + s * 8), 4000u), values = At<uint32_t>(at + s * 8 + 4);
                for (uint32_t k = 0; k < keys * channels; ++k)
                    if (const float v = At<float>(values + k * 4); v < 1000.0f)
                        most = std::max(most, v);
            }
            return most < 0.0f ? none : most;
        }
    };

    void Real()
    {
        const char* folder = std::getenv("WXL_LAMP_MODELS");
        if (!folder || !*folder)
        {
            std::printf("     no real models (WXL_LAMP_MODELS): skipped\n");
            return;
        }
        Error stock, halved, cut;
        uint32_t files = 0, lit = 0;
        bool sound = true;
        std::error_code ec;
        for (std::filesystem::recursive_directory_iterator it(folder, ec), last; !ec && it != last; it.increment(ec))
        {
            std::string extension = it->path().extension().string();
            for (char& c : extension)
                c = static_cast<char>(c >= 'A' && c <= 'Z' ? c + 32 : c);
            if (extension != ".m2")
                continue;
            std::ifstream in(it->path(), std::ios::binary);
            Model m;
            m.bytes.assign(std::istreambuf_iterator<char>(in), {});
            if (m.bytes.size() < 0x130)
                continue;
            m.base = std::memcmp(m.bytes.data(), "MD21", 4) == 0 ? 8 : 0;
            if (m.At<uint32_t>(0) != 0x3032444D)
                continue;
            ++files;
            const bool newer = m.At<uint32_t>(4) > 264;
            const uint32_t lights = std::min(m.At<uint32_t>(0x108), 64u), at = m.At<uint32_t>(0x10C);
            lit += lights ? 1 : 0;
            for (uint32_t i = 0; i < lights; ++i)
            {
                const size_t light = at + size_t{i} * 0x9C;
                if (m.At<uint16_t>(light) != 1)
                    continue;
                const float strength = m.Greatest(light + 0x38, 3, 1.0f) * m.Greatest(light + 0x4C, 1, 1.0f);
                const float middle = 0.5f * (m.Greatest(light + 0x60, 1, 0.0f) + m.Greatest(light + 0x74, 1, 0.0f));
                // A newer file's light may be drawn halved at the middle of its start and its end; the client's terms are for all.
                for (const bool own : {false, true})
                {
                    if (own && (!newer || !(middle > 0.05f)))
                        continue;
                    const Curve curve = own ? Halved(strength, middle) : Stock(strength);
                    Fit fit;
                    if (!FitOf(curve, fit))
                        continue;
                    sound = Sound(curve, fit) && sound;
                    (Cut(curve) ? cut : own ? halved : stock).Add(Compare(curve, fit));
                }
            }
        }
        std::printf("     %u model files, %u with lights\n", files, lit);
        stock.Tell("the client's terms");
        halved.Tell("halved at the middle of the file's start and end");
        cut.Tell("cut at 60 yards");
        Check(files > 0 && sound, "real models: the lamps of every light fall without an edge");
        Check(stock.shownMost < 0.045f && halved.shownMost < 0.045f && stock.linearMost < 0.09f && halved.linearMost < 0.09f,
              "real models: 0.045 as shown at most, 0.09 in linear light, those cut left out");
    }
}

int main()
{
    MadeUp();
    Real();
    return check::Finish();
}
