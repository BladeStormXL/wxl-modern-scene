// SPDX-License-Identifier: GPL-3.0-or-later
// One of the client's point lights as lamps of a renderer that lights in linear light (wxl.gxlamps). No client code: linked by
// the DLL and the tests.
//
// The client's programs give a light 1 / (c + l d + q d^2) of its colour (CShaderEffect::ComputeLocalLights 0x00872900), without
// an end, hold the lit sum to 1 and write it as it is shown. A lamp gives its whole colour up to its start, then the square of
// what is left of the way to its end, in linear light. What the light shows at a distance, held to 1 and brought to linear light
// (to the power 2.2), is met by the sum of three lamps in its place: one start for the three, so that they are whole as far as
// the light is, and three ends.

#pragma once

#include "maplight/LightFile.hpp"

#include <wxl/abi/GxLamps.h>

#include <cstdint>

namespace scene::lamps
{
    using maplight::Vec3;

    /// A light by the distance: its brightest channel over the client's three terms.
    struct Curve
    {
        float strength = 0.0f;
        float constant = 1.0f, linear = 0.0f, quadratic = 0.0f;
    };

    /// The lamps a light becomes at most.
    inline constexpr uint32_t kLampsOfALight = 3;

    /// The least a light shows that is kept, 1 the most the client shows: under 8 steps of 255, in linear light half a
    /// thousandth of white. The last lamp ends there.
    inline constexpr float kSeen = 0.03f;

    /// No lamp of a model's light reaches further, in yards. The client looks for a draw's lights in the squares of 20 yards that
    /// its sphere touches when half a square larger (CM2Scene::SelectLights 0x0081E400): a light gets to no draw whose sphere is
    /// over 30 yards away. A chunk of ground is in a sphere of some 25 yards.
    inline constexpr float kFarthest = 60.0f;

    /// The three lamps of a curve: `weight` is a part of white in linear light, their sum what the light shows at its place.
    struct Fit
    {
        float start = 0.0f;
        float end[kLampsOfALight] = {};
        float weight[kLampsOfALight] = {};
    };

    /// What the client shows of the curve at a distance: 0 to 1, as shown.
    float Shown(const Curve& curve, float distance);

    /// The distance from which the client shows less than `shown`: 0 when it never shows so much, kFarthest at most.
    float DistanceOf(const Curve& curve, float shown);

    /// The lamps of a curve. False when the light shows nothing, or its terms are no light's.
    bool FitOf(const Curve& curve, Fit& fit);

    /// What the lamps of a fit give at a distance, in linear light.
    float Given(const Fit& fit, float distance);

    /// A channel brought to linear light.
    float Linear(float shown);
}
