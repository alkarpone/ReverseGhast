#pragma once

#include "KickSettings.h"
#include "ProcessingControls.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <mutex>

namespace reverseghast::dsp
{
    class KickSampleStore final : private juce::Thread
    {
    public:
        struct Sample
        {
            std::vector<Stereo> frames;
            double rate = 0;
        };
        enum class Status { empty, loading, ready, unavailable };
        struct View
        {
            juce::String path;
            std::array<std::array<float, 2>, 256> waveform {};
            Status status = Status::empty;
        };

        KickSampleStore();
        ~KickSampleStore() override;
        void load (juce::String path);
        View view() const;
        juce::String path() const;
        const Sample* pinForBlock() noexcept;

    private:
        void run() override;
        void publish (Sample&&);
        static Sample decode (const juce::String&);
        static void summarise (const Sample&, View&);
        mutable std::mutex mutex;
        View display;
        unsigned request = 0;
        std::array<Sample, 3> slots;
        // Low two bits are the published slot. The next two are the audio
        // reader's pinned slot. Publishing cannot overwrite either slot.
        std::atomic<unsigned> slotState { 0 };
    };

    class KickPreview
    {
    public:
        void prepare (double sampleRate) noexcept;
        void reset() noexcept;
        void configure (const KickSettings::Preview&, const KickSampleStore::Sample*) noexcept;
        bool trigger() noexcept;
        Stereo next() noexcept;
    private:
        double rate = 48000, phase = 0, position = 0, end = 0, start = 0;
        double increment = 0, fadeIn = 1, fadeOut = 1;
        float pitch = 0, amp = 0, click = 0;
        float pitchRate = 0, ampRate = 0, clickRate = 0, drive = 1;
        Ramp output, bridge;
        Stereo last, correction;
        const KickSampleStore::Sample* sample = nullptr;
        KickSettings::Preview settings, note;
        bool running = false, connect = false, fresh = true;
    };
}
