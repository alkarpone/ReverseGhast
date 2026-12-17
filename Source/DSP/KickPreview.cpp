#include "KickPreview.h"

namespace reverseghast::dsp
{
    KickSampleStore::KickSampleStore() : Thread ("ReverseGhast kick sample loader") {}

    KickSampleStore::~KickSampleStore()
    {
        stopThread (-1);
    }

    void KickSampleStore::load (juce::String pathToLoad)
    {
        {
            const std::lock_guard<std::mutex> lock (mutex);
            if (pathToLoad == display.path && display.status != Status::unavailable)
                return;
            display = {};
            display.path = std::move (pathToLoad);
            display.status = display.path.isEmpty() ? Status::empty : Status::loading;
            ++request;
            publish ({});
            if (! isThreadRunning())
                startThread (juce::Thread::Priority::low);
        }
        notify();
    }

    KickSampleStore::View KickSampleStore::view() const
    {
        const std::lock_guard<std::mutex> lock (mutex);
        return display;
    }

    juce::String KickSampleStore::path() const
    {
        const std::lock_guard<std::mutex> lock (mutex);
        return display.path;
    }

    const KickSampleStore::Sample* KickSampleStore::pinForBlock() noexcept
    {
        auto state = slotState.load (std::memory_order_acquire);
        const auto published = state & 3u;
        auto pinned = state >> 2u;
        if (published != pinned
            && slotState.compare_exchange_strong (state, published | (published << 2u), std::memory_order_acq_rel))
            pinned = published;
        return &slots[pinned];
    }

    void KickSampleStore::publish (Sample&& sample)
    {
        auto state = slotState.load (std::memory_order_acquire);
        unsigned slot = 0;
        while (slot == (state & 3u) || slot == (state >> 2u))
            ++slot;
        slots[slot] = std::move (sample);
        // The audio thread can only pin the currently published slot.
        while (! slotState.compare_exchange_weak (state, slot | (state & 12u), std::memory_order_acq_rel)) {}
    }

    KickSampleStore::Sample KickSampleStore::decode (const juce::String& path)
    {
        if (! juce::File::isAbsolutePath (path))
            return {};
        const juce::File file (path);
        if (! file.hasFileExtension ("wav;wave;aif;aiff") || ! file.existsAsFile())
            return {};
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
        if (reader == nullptr || ! std::isfinite (reader->sampleRate) || reader->sampleRate < 1000
            || reader->sampleRate > 384000 || reader->numChannels == 0 || reader->numChannels > 2
            || reader->lengthInSamples < 2 || reader->lengthInSamples > reader->sampleRate * 30)
            return {};
        Sample result;
        result.rate = reader->sampleRate;
        result.frames.resize (static_cast<size_t> (reader->lengthInSamples));
        juce::AudioBuffer<float> data (static_cast<int> (reader->numChannels), 4096);
        for (size_t offset = 0; offset < result.frames.size(); offset += 4096)
        {
            const auto count = static_cast<int> (std::min<size_t> (4096, result.frames.size() - offset));
            if (! reader->read (&data, 0, count, static_cast<juce::int64> (offset), true, data.getNumChannels() == 2))
                return {};
            for (int i = 0; i < count; ++i)
                result.frames[offset + static_cast<size_t> (i)] = {
                    std::clamp (finiteSample (data.getSample (0, i)), -4.0f, 4.0f),
                    std::clamp (finiteSample (data.getSample (data.getNumChannels() - 1, i)), -4.0f, 4.0f) };
        }
        return result;
    }

    void KickSampleStore::summarise (const Sample& sample, View& view)
    {
        for (size_t i = 0; i < view.waveform.size() && ! sample.frames.empty(); ++i)
        {
            const auto start = i * sample.frames.size() / view.waveform.size();
            const auto end = std::max (start + 1, (i + 1) * sample.frames.size() / view.waveform.size());
            for (size_t j = start; j < end; ++j)
            {
                const auto x = sample.frames[j];
                view.waveform[i][0] = std::min ({ view.waveform[i][0], x.left, x.right });
                view.waveform[i][1] = std::max ({ view.waveform[i][1], x.left, x.right });
            }
        }
    }

    void KickSampleStore::run()
    {
        unsigned processed = 0;
        while (! threadShouldExit())
        {
            View next;
            unsigned job = 0;
            {
                const std::lock_guard<std::mutex> lock (mutex);
                job = request;
                next.path = display.path;
            }
            if (job == processed)
            {
                wait (-1);
                continue;
            }
            auto sample = decode (next.path);
            next.status = next.path.isEmpty() ? Status::empty
                        : sample.frames.empty() ? Status::unavailable : Status::ready;
            summarise (sample, next);
            const std::lock_guard<std::mutex> lock (mutex);
            if (request == job)
            {
                display = std::move (next);
                publish (std::move (sample));
            }
            processed = job;
        }
    }

    void KickPreview::prepare (double sampleRate) noexcept
    {
        rate = sampleRate;
        output.reset (rate, 0.006);
        bridge.reset (rate, 0.0025);
        clickRate = 1.0f - coefficient (rate, 1.4f);
        reset();
    }

    void KickPreview::reset() noexcept
    {
        running = connect = false;
        fresh = true;
        sample = nullptr;
        bridge.setCurrentAndTargetValue (0.0f);
        last = correction = {};
    }

    void KickPreview::configure (const KickSettings::Preview& s, const KickSampleStore::Sample* nextSample) noexcept
    {
        if (sample != nextSample && note.useSample)
        {
            running = false;
            connect = true;
        }
        if (s.route == PreviewRoute::off && settings.route != PreviewRoute::off)
        {
            running = false;
            connect = true;
        }
        settings = s;
        sample = nextSample;
        set (output, amplitude (s.level), fresh);
        fresh = false;
    }

    bool KickPreview::trigger() noexcept
    {
        if (settings.route == PreviewRoute::off || (settings.useSample && (sample == nullptr || sample->frames.empty())))
            return false;
        note = settings;
        running = connect = true;
        phase = 0;
        pitch = amp = click = 1;
        drive = amplitude (note.drive);
        pitchRate = 1.0f - coefficient (rate, note.pitchDecay);
        ampRate = 1.0f - coefficient (rate, note.ampDecay / 3.0f);
        if (note.useSample)
        {
            const auto length = static_cast<double> (sample->frames.size());
            start = std::min (length - 1, note.start * length);
            end = std::clamp (note.end * length, start + 1, length);
            position = start;
            increment = sample->rate / rate * std::exp2 (note.tune / 12.0);
            fadeIn = std::max (0.0015, note.fadeIn * 0.001) * rate * increment;
            fadeOut = std::max (0.0015, note.fadeOut * 0.001) * rate * increment;
            drive = amplitude (note.gain);
        }
        return true;
    }

    Stereo KickPreview::next() noexcept
    {
        Stereo x {};
        if (running && note.useSample)
        {
            const auto i = static_cast<size_t> (position);
            const auto j = std::min (i + 1, sample->frames.size() - 1);
            const auto fade = std::clamp (std::min ((position - start) / fadeIn, (end - position) / fadeOut), 0.0, 1.0);
            x = mix (sample->frames[i], sample->frames[j], static_cast<float> (position - static_cast<double> (i)));
            x.left *= static_cast<float> (drive * fade);
            x.right *= static_cast<float> (drive * fade);
            position += increment;
            running = position < end;
        }
        else if (running)
        {
            phase += mix (note.endHz, note.startHz, pitch) / rate;
            if (phase >= 1.0) phase -= 1.0;
            const auto radians = phase * juce::MathConstants<double>::twoPi;
            const auto transient = click * note.click * static_cast<float> (std::sin (radians * 7.0));
            const auto tone = static_cast<float> (std::sin (radians));
            const auto y = std::tanh (drive * (tone + transient) * amp);
            x = { y, y };
            pitch *= pitchRate;
            click *= clickRate;
            amp *= ampRate;
            running = amp > 1.0e-5f;
        }
        const auto level = output.getNextValue();
        x.left *= level;
        x.right *= level;
        if (connect)
        {
            correction = { last.left - x.left, last.right - x.right };
            bridge.setCurrentAndTargetValue (1);
            bridge.setTargetValue (0);
            connect = false;
        }
        const auto weight = bridge.getNextValue();
        last = { x.left + correction.left * weight, x.right + correction.right * weight };
        return last;
    }
}
