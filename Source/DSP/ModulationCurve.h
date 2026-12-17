#pragma once

#include <algorithm>
#include <array>
#include <cmath>

namespace reverseghast::mod
{
    struct CurvePoint
    {
        float x = 0, y = 0, tension = 0;
    };

    // Tension belongs to the segment leaving a point. Endpoints are fixed in time.
    struct Curve
    {
        static constexpr int capacity = 32;
        std::array<CurvePoint, capacity> points {{ { 0, 0, 0 }, { 0.5f, 1, 0 }, { 1, 0, 0 } }};
        int size = 3;

        void sanitize() noexcept;
        bool insert (CurvePoint) noexcept;
        void erase (int) noexcept;
        void move (int, float x, float y, int xGrid = 0, int yGrid = 0) noexcept;
        void mirrorTime() noexcept;
        void invert() noexcept;
        float evaluate (float x) const noexcept;
    };

    struct CurveTable
    {
        static constexpr int intervals = 512;
        std::array<float, intervals + 1> values {};
        void compile (const Curve&) noexcept;
        float evaluate (float x) const noexcept;
    };

    float bounded (float value, float low, float high, float fallback = 0) noexcept;
    float bend (float x, float tension) noexcept;
}
