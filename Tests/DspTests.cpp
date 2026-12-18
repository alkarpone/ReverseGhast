#include "DSP/ClipperProcessor.h"
#include "DSP/MeteringData.h"
#include "DSP/PhaserFilterProcessor.h"
#include "DSP/SpectrumAnalysis.h"
#include "DSP/SpectrumFifo.h"
#include "PluginProcessor.h"

#include <iostream>
#include <limits>
#include <stdexcept>

void testSynthesis();
void testDistortion();
void testDevelopmentEditor();

namespace
{
    void require (bool condition, const char* message)
    {
        if (! condition)
            throw std::runtime_error (message);
    }

    void testInstrument()
    {
        reverseghast::PluginProcessor processor;
        require (processor.getName() == JucePlugin_Name
                 && processor.getName().startsWith ("ReverseGhast") && JucePlugin_IsSynth,
                 "Incorrect instrument identity");
        require (processor.acceptsMidi() && ! processor.producesMidi() && ! processor.isMidiEffect(),
                 "Incorrect MIDI configuration");
        require (processor.getBusCount (true) == 1 && processor.getTotalNumInputChannels() == 0
                 && processor.getTotalNumOutputChannels() == 2 && ! processor.getVST3ClientExtensions()->getPluginHasMainInput(),
                 "Expected a disabled auxiliary input and stereo instrument output");

        auto monoLayout = processor.getBusesLayout();
        monoLayout.outputBuses.set (0, juce::AudioChannelSet::mono());
        require (processor.setBusesLayout (monoLayout), "Mono output was rejected");

        processor.prepareToPlay (48000.0, 64);
        const auto latency = processor.getLatencySamples();
        juce::AudioBuffer<float> audio (1, latency + 64);
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::noteOn (1, 36, 1.0f), 0);
        audio.setSample (0, 0, 1.0f);
        processor.processBlock (audio, midi);
        require (latency > 0 && audio.getMagnitude (0, latency) == 0.0f
                 && audio.getMagnitude (latency, 64) > 0.0f && midi.isEmpty(),
                 "Instrument should clear input, render the MIDI note and consume MIDI");

        juce::MemoryBlock state;
        processor.getStateInformation (state);
        auto xml = juce::AudioProcessor::getXmlFromBinary (state.getData(), (int) state.getSize());
        require (xml != nullptr && xml->hasTagName ("ReverseGhastState"), "Incorrect state identifier");
        xml->setAttribute ("testAttribute", 1);
        juce::AudioProcessor::copyXmlToBinary (*xml, state);
        processor.setStateInformation (state.getData(), (int) state.getSize());

        juce::XmlElement foreignState ("PARAMETERS");
        juce::AudioProcessor::copyXmlToBinary (foreignState, state);
        processor.setStateInformation (state.getData(), (int) state.getSize());
        processor.getStateInformation (state);
        xml = juce::AudioProcessor::getXmlFromBinary (state.getData(), (int) state.getSize());
        require (xml != nullptr && xml->getIntAttribute ("testAttribute") == 1,
                 "State failed to round-trip or accepted a foreign state root");
    }

    void testAnalysis()
    {
        using namespace reverseghast::dsp;
        SpectrumFifo fifo;
        SpectrumAnalysis analysis;
        MeteringData meter;
        constexpr int bin = 16;
        fifo.prepare (2 * SpectrumAnalysis::fftSize);
        juce::AudioBuffer<float> audio (2, SpectrumAnalysis::fftSize);
        for (int i = 0; i < audio.getNumSamples(); ++i)
        {
            const auto phase = juce::MathConstants<float>::twoPi * bin * i / SpectrumAnalysis::fftSize;
            audio.setSample (0, i, 0.5f * std::sin (phase));
            audio.setSample (1, i, 0.0f);
        }

        meter.pushOutputPeak (audio.getMagnitude (0, audio.getNumSamples()));
        require (meter.getOutputPeak() == 0.5f, "Peak meter did not preserve the maximum");
        fifo.push (audio);
        std::array<float, SpectrumAnalysis::fftSize> samples {};
        require (fifo.pop (samples.data(), (int) samples.size()) == (int) samples.size(),
                 "Spectrum FIFO did not publish the full frame");
        require (std::abs (samples[32] - 0.25f) < 0.000001f, "Spectrum FIFO altered the stereo mixdown");

        for (const auto sample : samples)
            analysis.pushSample (sample);
        const auto first = analysis.getMagnitudesDb()[(size_t) bin];
        require (std::abs (first + 18.0618f) < 0.05f, "FFT changed the Hann-window magnitude scale");

        for (const auto sample : samples)
            analysis.pushSample (sample * 0.5f);
        require (std::abs (analysis.getMagnitudesDb()[(size_t) bin] - first + 0.35f * 6.0206f) < 0.001f,
                 "FFT changed the dB smoothing response");
    }

    void testPhaser()
    {
        using Phaser = reverseghast::dsp::PhaserFilterProcessor;
        // Validate the displayed complex transfer function against measured audio.
        for (int shape = 0; shape < 4; ++shape)
            for (const auto sr : { 32000.0, 48000.0, 96000.0 })
              for (const auto depth : { 0.0f, 45.0f, 100.0f })
            {
                Phaser::Settings p;
                p.enabled = true; p.shape = shape; p.resonance = 70; p.mix = 65;
                p.depth = depth;
                const auto bank = Phaser::makeBank (p, sr, 0);
                for (const auto hz : { 213.0, 713.0, 2713.0, 8713.0 })
                {
                    Phaser filter;
                    filter.setParameters (p);
                    filter.prepare ({ sr, 256, 2 });
                    juce::AudioBuffer<float> buffer (2, 256);
                    double inputEnergy = 0, outputEnergy = 0;
                    for (int block = 0; block < 128; ++block)
                    {
                        for (int n = 0; n < 256; ++n)
                        {
                            const auto x = 0.1f * (float) std::sin (juce::MathConstants<double>::twoPi * hz * (block * 256 + n) / sr);
                            buffer.setSample (0, n, x);
                            buffer.setSample (1, n, 0.0f);
                            if (block >= 64) inputEnergy += x * x;
                        }
                        filter.process (buffer);
                        for (int n = 0; n < 256; ++n)
                        {
                            require (buffer.getSample (1, n) == 0, "Phaser has stereo crosstalk");
                            if (block >= 64) outputEnergy += buffer.getSample (0, n) * buffer.getSample (0, n);
                        }
                    }
                    const auto measured = 10.0 * std::log10 (outputEnergy / inputEnergy);
                    require (std::abs (measured - Phaser::responseDb (bank, hz, sr, p.mix)) < 0.08,
                             "Phaser preview differs from measured DSP response");
                }
                auto quiet = p;
                quiet.resonance = 0;
                const auto quietBank = Phaser::makeBank (quiet, sr, 0);
                double peak = -100, quietPeak = -100;
                for (int i = 0; i < 600; ++i)
                {
                    const auto hz = 20.0 * std::pow (sr * 0.45 / 20.0, i / 599.0);
                    peak = juce::jmax (peak, Phaser::responseDb (bank, hz, sr, 100));
                    quietPeak = juce::jmax (quietPeak, Phaser::responseDb (quietBank, hz, sr, 100));
                }
                require (peak > quietPeak + 3, "Resonance did not increase peaks");

                auto noCuts = p;
                noCuts.depth = 0;
                const auto noCutsBank = Phaser::makeBank (noCuts, sr, 0);
                for (size_t i = 3; i < bank.size(); ++i)
                    require (bank[i] == noCutsBank[i], "Depth changed upper peak coefficients");
                auto cutsOnly = noCutsBank;
                for (size_t i = 3; i < cutsOnly.size(); ++i)
                    cutsOnly[i] = { 1, 0, 0, 1, 0, 0 };
                require (std::abs (Phaser::responseDb (cutsOnly, 900, sr, 100)) < 0.00001,
                         "Depth zero did not flatten the cuts");
            }

        // Exercise automation, high resonance, shape transitions and variable block sizes.
        juce::Random random (45678);
        for (const auto sr : { 8000.0, 44100.0, 48000.0, 96000.0, 192000.0 })
            for (const auto channels : { 1, 2 })
            {
                Phaser filter;
                filter.prepare ({ sr, 1024, (juce::uint32) channels });
                juce::AudioBuffer<float> buffer (channels, 1024);
                for (int block = 0; block < 240; ++block)
                {
                    Phaser::Settings p;
                    p.enabled = block < 220; p.shape = (block / 40) % 4;
                    p.centreHz = block % 2 ? 20.0f : 20000.0f; p.spread = block % 3 ? 0.25f : 3.0f;
                    p.resonance = 100; p.motion = 100; p.rateHz = 10;
                    p.depth = block % 5 == 0 ? 0.0f : block % 5 == 1 ? 50.0f : 100.0f;
                    filter.setParameters (p);
                    const auto samples = block % 3 == 0 ? 1 : block % 3 == 1 ? 17 : 1024;
                    buffer.setSize (channels, samples, false, false, true);
                    for (int ch = 0; ch < channels; ++ch)
                        for (int n = 0; n < samples; ++n)
                            buffer.setSample (ch, n, (random.nextFloat() - 0.5f) * 0.2f);
                    filter.process (buffer);
                    for (int ch = 0; ch < channels; ++ch)
                        for (int n = 0; n < samples; ++n)
                            if (! std::isfinite (buffer.getSample (ch, n)) || std::abs (buffer.getSample (ch, n)) >= 64)
                                throw std::runtime_error ("Phaser automation: sr=" + std::to_string (sr)
                                    + " block=" + std::to_string (block) + " sample=" + std::to_string (buffer.getSample (ch, n)));
                }
            }

    }

    void testClipper()
    {
        using Clipper = reverseghast::dsp::ClipperProcessor;
        for (const auto db : { -24.0, -12.0, 0.0 })
        {
            const auto ceiling = juce::Decibels::decibelsToGain (db);
            double previous = 0;
            for (int n = 0; n <= 10000; ++n)
            {
                const auto x = n * ceiling / 1000.0;
                const auto y = Clipper::softClip (x, ceiling);
                require (y >= previous && y <= ceiling, "Soft clip is non-monotonic or exceeds threshold");
                require (Clipper::softClip (-x, ceiling) == -y, "Soft clip is asymmetric");
                if (x <= ceiling * 0.5)
                    require (y == x, "Soft clip changed audio below the knee");
                previous = y;
            }
            const auto knee = ceiling * 0.5;
            const auto step = ceiling * 0.00001;
            require (std::abs ((Clipper::softClip (knee + step, ceiling) - knee) / step - 1.0) < 0.001,
                     "Soft clip knee has a discontinuous slope");
        }

        juce::Random random (67788);
        for (const auto sr : { 8000.0, 44100.0, 48000.0, 96000.0, 192000.0 })
            for (const auto channels : { 1, 2 })
                for (const auto amount : { 0.0f, 50.0f, 100.0f })
                {
                    Clipper clipper;
                    clipper.prepare ({ sr, 1024, (juce::uint32) channels });
                    juce::AudioBuffer<float> buffer (channels, 1024);
                    for (int block = 0; block < 40; ++block)
                    {
                        Clipper::Settings p;
                        p.enabled = true; p.mixPercent = amount;
                        p.inputDb = block % 2 ? 24.0f : -24.0f;
                        p.outputDb = block % 3 ? 12.0f : -24.0f;
                        p.thresholdDb = block % 2 ? -24.0f : 0.0f;
                        clipper.setParameters (p);
                        const auto samples = block % 3 == 0 ? 1 : block % 3 == 1 ? 17 : 1024;
                        buffer.setSize (channels, samples, false, false, true);
                        for (int ch = 0; ch < channels; ++ch)
                            for (int n = 0; n < samples; ++n)
                                buffer.setSample (ch, n, (random.nextFloat() - 0.5f) * 200.0f);
                        if (samples >= 17)
                        {
                            buffer.setSample (0, 0, std::numeric_limits<float>::infinity());
                            buffer.setSample (0, 1, std::numeric_limits<float>::quiet_NaN());
                            buffer.setSample (0, 2, std::numeric_limits<float>::max());
                        }
                        clipper.process (buffer);
                        for (int ch = 0; ch < channels; ++ch)
                            for (int n = 0; n < samples; ++n)
                                require (std::isfinite (buffer.getSample (ch, n)) && std::abs (buffer.getSample (ch, n)) <= 1.0f,
                                         "Clipper exceeded 0 dBFS under automation");
                    }
                    // After the disable ramp, bypass must be exact, even for over-unity input.
                    Clipper::Settings off;
                    clipper.setParameters (off);
                    buffer.setSize (channels, 1024, false, false, true);
                    for (int block = 0; block < 8; ++block)
                        clipper.process (buffer);
                    buffer.clear();
                    buffer.setSample (0, 0, 1.5f);
                    clipper.process (buffer);
                    require (buffer.getSample (0, 0) == 1.5f, "Clipper bypass is not exact");
                }

    }
}

void testLoudness();
void benchmarkLoudness();
void testKickBass();
void benchmarkKickBass();
void testModulation();
void benchmarkModulation();
void testSmartMacros();
void benchmarkSmartMacros();

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI initialiseJuce;
    try
    {
        if (argc > 1 && juce::String (argv[1]) == "--editor")
        {
            testDevelopmentEditor();
            std::cout << "Development editor checks passed.\n";
            return 0;
        }
        if (argc > 1 && juce::String (argv[1]) == "--phase04-benchmark")
        {
            benchmarkLoudness();
            return 0;
        }
        if (argc > 1 && juce::String (argv[1]) == "--phase05-benchmark")
        {
            benchmarkKickBass();
            return 0;
        }
        if (argc > 1 && juce::String (argv[1]) == "--phase06-benchmark")
        {
            benchmarkModulation();
            return 0;
        }
        if (argc > 1 && juce::String (argv[1]) == "--phase07-benchmark")
        {
            benchmarkSmartMacros();
            return 0;
        }
        testPhaser();
        testClipper();
        testAnalysis();
        testInstrument();
        testSynthesis();
        testDistortion();
        testLoudness();
        testKickBass();
        testModulation();
        testSmartMacros();
        std::cout << "DSP, analysis, synthesis, distortion, loudness, kick/bass, modulation and Smart Macro checks passed.\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
