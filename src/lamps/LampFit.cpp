// SPDX-License-Identifier: GPL-3.0-or-later
// A point light of the client as three lamps (see LampFit.hpp).

#include "lamps/LampFit.hpp"

#include <algorithm>
#include <cmath>

namespace scene::lamps
{
    namespace
    {
        // Found by a search over the point lights of the models of two clients (tests/LampFitTest.cpp says how near they come).
        constexpr float kWhole = 0.975f;       ///< the lamps are whole up to where the light shows this part of its most
        constexpr float kFirstShown = 0.5f;    ///< the first lamp ends where the light shows this
        constexpr float kSecondShown = 0.165f; ///< and the second there
        constexpr float kSecondMet = 0.06f;    ///< of the way from the first end to the second: the second lamp's strength is found there
        constexpr float kThirdMet = 0.105f;    ///< and the third's, of the way from the second end to the third

        // The bounds of the start and of the ends, as parts of the way: they come into play for a light cut at kFarthest, and for
        // one too weak to show kFirstShown. Without them two ends would meet, which is an edge.
        constexpr float kStartMost = 0.5f;
        constexpr float kFirstMost = 0.18f, kFirstLeast = 0.15f;
        constexpr float kSecondMost = 0.42f, kSecondLeast = 0.15f;

        float Fall(float distance, float start, float end)
        {
            const float left = 1.0f - std::clamp((distance - start) / (end - start), 0.0f, 1.0f);
            return left * left;
        }
    }

    float Linear(float shown) { return shown > 0.0f ? std::pow(shown, 2.2f) : 0.0f; }

    float Shown(const Curve& curve, float distance)
    {
        const float under = curve.constant + distance * (curve.linear + distance * curve.quadratic);
        return under > curve.strength ? curve.strength / under : 1.0f;
    }

    float DistanceOf(const Curve& curve, float shown)
    {
        // c + l d + q d^2 = strength / shown, its one root above 0.
        const float left = curve.strength / shown - curve.constant;
        if (!(left > 0.0f))
            return 0.0f;
        const float under = curve.linear + std::sqrt(curve.linear * curve.linear + 4.0f * curve.quadratic * left);
        return under * kFarthest > 2.0f * left ? 2.0f * left / under : kFarthest;
    }

    bool FitOf(const Curve& curve, Fit& fit)
    {
        if (!(curve.strength > 0.0f && std::isfinite(curve.strength) && curve.constant >= 0.0f && std::isfinite(curve.constant) &&
              curve.linear >= 0.0f && std::isfinite(curve.linear) && curve.quadratic >= 0.0f && std::isfinite(curve.quadratic)))
            return false;
        const float most = Shown(curve, 0.0f);
        const float reach = DistanceOf(curve, kSeen);
        if (most <= kSeen || !(reach > 0.0f))
            return false;
        const float start = std::min(DistanceOf(curve, most * kWhole), reach * kStartMost);
        const float way = reach - start;
        const float second = std::clamp(DistanceOf(curve, kSecondShown), start + way * kSecondLeast, start + way * kSecondMost);
        const float first = std::clamp(DistanceOf(curve, kFirstShown), start + (second - start) * kFirstLeast,
                                       std::max(start + (second - start) * kFirstLeast, std::min(second, start + way * kFirstMost)));

        // Each strength from the far end: where the third lamp is alone, then where the second joins it, then the rest at the start.
        const float whole = Linear(most);
        const float farMet = second + (reach - second) * kThirdMet;
        const float midMet = first + (second - first) * kSecondMet;
        const float third = std::min(whole, Linear(Shown(curve, farMet)) / Fall(farMet, start, reach));
        const float middle = std::clamp((Linear(Shown(curve, midMet)) - third * Fall(midMet, start, reach)) / Fall(midMet, start, second),
                                        0.0f, whole - third);
        fit.start = start;
        fit.end[0] = first, fit.end[1] = second, fit.end[2] = reach;
        fit.weight[0] = std::max(0.0f, whole - third - middle), fit.weight[1] = middle, fit.weight[2] = third;
        return true;
    }

    float Given(const Fit& fit, float distance)
    {
        float sum = 0.0f;
        for (uint32_t i = 0; i < kLampsOfALight; ++i)
            sum += fit.weight[i] * Fall(distance, fit.start, fit.end[i]);
        return sum;
    }
}
