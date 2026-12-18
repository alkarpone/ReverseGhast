#pragma once

#include "DSP/ModulationCurve.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace reverseghast
{
    class CurveCanvas final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        void paint (juce::Graphics& g) override
        {
            g.fillAll (juce::Colour (0xff202328));
            if (curve == nullptr) return;
            const auto area = getLocalBounds().toFloat().reduced (9.0f);
            const auto point = [&] (float x, float y)
            { return juce::Point<float> { area.getX() + x * area.getWidth(), area.getBottom() - y * area.getHeight() }; };
            g.setColour (juce::Colour (0xff41484e));
            for (int i = 0; i <= 8; ++i)
            {
                const auto p = i / 8.0f;
                g.drawLine ({ point (p, 0), point (p, 1) });
                g.drawLine ({ point (0, p), point (1, p) });
            }
            juce::Path graph;
            graph.startNewSubPath (point (0, curve->evaluate (0)));
            for (int i = 1; i <= 192; ++i)
            {
                const auto x = i / 192.0f;
                graph.lineTo (point (x, curve->evaluate (x)));
            }
            g.setColour (juce::Colour (0xff85c8c0));
            g.strokePath (graph, juce::PathStrokeType (2.0f));
            g.drawLine ({ point (position, 0), point (position, 1) });
            for (int i = 0; i < curve->size; ++i)
            {
                const auto xy = point (curve->points[i].x, curve->points[i].y);
                g.setColour (i == selected ? juce::Colours::white : juce::Colour (0xff85c8c0));
                g.fillEllipse (juce::Rectangle<float> (8, 8).withCentre (xy));
            }
        }

        void mouseDown (const juce::MouseEvent& event) override
        {
            if (curve == nullptr) return;
            auto p = normalized (event.position);
            selected = hit (p);
            if (event.mods.isPopupMenu())
            {
                curve->erase (selected);
                selected = -1;
                update();
                return;
            }
            if (selected < 0 && event.getNumberOfClicks() >= 2)
            {
                if (snapX) p.x = std::round (8 * p.x) / 8;
                if (snapY) p.y = std::round (8 * p.y) / 8;
                if (curve->insert ({ p.x, p.y, 0 })) selected = hit (p);
            }
            if (selected >= 0) tensionStart = curve->points[selected].tension;
            update();
        }

        void mouseDrag (const juce::MouseEvent& event) override
        {
            if (curve == nullptr || selected < 0 || event.mods.isPopupMenu()) return;
            if (event.mods.isShiftDown())
                curve->points[selected].tension = std::clamp (tensionStart - event.getDistanceFromDragStartY() * 0.02f, -1.0f, 1.0f);
            else
            {
                const auto p = normalized (event.position);
                curve->move (selected, p.x, p.y, snapX ? 8 : 0, snapY ? 8 : 0);
            }
            update();
        }

        mod::Curve* curve = nullptr;
        int selected = -1;
        float position = 0;
        bool snapX = false, snapY = false;
        std::function<void()> changed;

    private:
        void update() { if (changed) changed(); repaint(); }
        juce::Point<float> normalized (juce::Point<float> p) const
        {
            const auto area = getLocalBounds().toFloat().reduced (9);
            return { (p.x - area.getX()) / area.getWidth(), (area.getBottom() - p.y) / area.getHeight() };
        }
        int hit (juce::Point<float> p) const
        {
            for (int i = 0; i < curve->size; ++i)
                if (std::abs (curve->points[i].x - p.x) * getWidth() < 11
                    && std::abs (curve->points[i].y - p.y) * getHeight() < 11)
                    return i;
            return -1;
        }
        float tensionStart = 0;
    };
}
