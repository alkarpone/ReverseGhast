#pragma once

#include "Modulation.h"

namespace reverseghast
{
    class PluginProcessor;

    namespace smart
    {
        class PatchVariation
        {
        public:
            explicit PatchVariation (PluginProcessor& owner) : processor (owner) {}
            bool generate (bool mutation);
            bool selectB (bool);
            bool undoMutation();
            void clear();
            bool isB() const;
            bool canCompare() const;
            bool canUndo() const;

        private:
            struct Patch
            {
                std::array<float, parameterCount> values;
                mod::Config modulation;
            };
            std::unique_ptr<Patch> capture() const;
            void apply (const Patch&);

            PluginProcessor& processor;
            mutable std::mutex historyMutex;
            std::array<std::unique_ptr<Patch>, 2> comparison;
            std::unique_ptr<Patch> previous;
            bool sideB = false;
        };
    }
}
