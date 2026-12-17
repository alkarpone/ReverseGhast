#include "ModulationCurve.h"

namespace reverseghast::mod
{
    namespace
    {
        constexpr float spacing = 0.001f;

        float snap (float value, int grid) noexcept
        {
            return grid > 0 ? std::round (value * grid) / grid : value;
        }
    }

    float bounded (float value, float low, float high, float fallback) noexcept
    {
        return std::clamp (std::isfinite (value) ? value : fallback, low, high);
    }

    float bend (float x, float tension) noexcept
    {
        // Linear through zero tension, with a continuous family of cubic shapes.
        const auto curved = tension >= 0 ? x * x * x : 1 - (1 - x) * (1 - x) * (1 - x);
        return x + std::abs (tension) * (curved - x);
    }

    void Curve::sanitize() noexcept
    {
        size = std::clamp (size, 2, capacity);
        for (int i = 0; i < size; ++i)
        {
            auto& p = points[i];
            p = { bounded (p.x, 0, 1), bounded (p.y, 0, 1), bounded (p.tension, -1, 1) };
        }
        std::stable_sort (points.begin(), points.begin() + size, [] (auto a, auto b) { return a.x < b.x; });
        points[0].x = 0;
        for (int i = 1; i < size - 1; ++i)
            points[i].x = std::clamp (points[i].x, points[i - 1].x + spacing, 1 - (size - 1 - i) * spacing);
        points[size - 1].x = 1;
    }

    bool Curve::insert (CurvePoint p) noexcept
    {
        if (size >= capacity || ! std::isfinite (p.x))
            return false;
        int i = 1;
        while (i < size - 1 && points[i].x < p.x)
            ++i;
        if (p.x - points[i - 1].x < spacing || points[i].x - p.x < spacing)
            return false;
        std::move_backward (points.begin() + i, points.begin() + size, points.begin() + size + 1);
        points[i] = { p.x, bounded (p.y, 0, 1), bounded (p.tension, -1, 1) };
        ++size;
        return true;
    }

    void Curve::erase (int i) noexcept
    {
        if (i > 0 && i < size - 1)
        {
            std::move (points.begin() + i + 1, points.begin() + size, points.begin() + i);
            --size;
        }
    }

    void Curve::move (int i, float x, float y, int xGrid, int yGrid) noexcept
    {
        if (i < 0 || i >= size)
            return;
        if (i > 0 && i < size - 1)
        {
            const auto low = points[i - 1].x + spacing;
            const auto high = points[i + 1].x - spacing;
            if (low <= high)
                points[i].x = bounded (snap (x, xGrid), low, high, points[i].x);
        }
        points[i].y = bounded (snap (y, yGrid), 0, 1, points[i].y);
    }

    void Curve::mirrorTime() noexcept
    {
        std::reverse (points.begin(), points.begin() + size);
        for (int i = 0; i < size; ++i)
        {
            points[i].x = 1 - points[i].x;
            points[i].tension = i + 1 < size ? -points[i + 1].tension : 0;
        }
    }

    void Curve::invert() noexcept
    {
        for (int i = 0; i < size; ++i)
            points[i].y = 1 - points[i].y;
    }

    float Curve::evaluate (float x) const noexcept
    {
        x = bounded (x, 0, 1);
        int i = 1;
        while (i < size - 1 && points[i].x < x)
            ++i;
        const auto& a = points[i - 1];
        const auto& b = points[i];
        return a.y + (b.y - a.y) * bend ((x - a.x) / (b.x - a.x), a.tension);
    }

    void CurveTable::compile (const Curve& curve) noexcept
    {
        for (int i = 0; i <= intervals; ++i)
            values[i] = curve.evaluate (static_cast<float> (i) / intervals);
    }

    float CurveTable::evaluate (float x) const noexcept
    {
        const auto position = std::clamp (x, 0.0f, 1.0f) * intervals;
        const auto i = std::min (static_cast<int> (position), intervals - 1);
        return values[i] + (values[i + 1] - values[i]) * (position - i);
    }
}
