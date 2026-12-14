#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <cmath>
#include <memory>
#include <vector>

namespace fh
{
constexpr float twoPi = juce::MathConstants<float>::twoPi;

//==============================================================================
// Band-limited oscillator with up to 8 unison voices and stereo spread.
//==============================================================================
enum class Wave { Saw = 0, Square, Triangle, Sine, Noise };

class UnisonOscillator
{
public:
    static constexpr int maxUnison = 8;

    void reset (juce::Random& rng)
    {
        for (auto& p : phases)
            p = rng.nextFloat();   // random start phase = fuller, "analog" sound
    }

    // Call once per control block. baseHz is the note frequency.
    void setPitch (double baseHz, double sampleRate, int numVoices, float detune, float spread)
    {
        voices = juce::jlimit (1, maxUnison, numVoices);
        gain = 1.0f / std::sqrt ((float) voices);

        for (int i = 0; i < voices; ++i)
        {
            const float pos = voices > 1 ? (2.0f * (float) i / (float) (voices - 1) - 1.0f) : 0.0f; // -1..1
            const double cents = (double) (detune * 50.0f * pos);
            const double hz = baseHz * std::pow (2.0, cents / 1200.0);
            incs[(size_t) i] = (float) juce::jlimit (0.0, 0.5, hz / sampleRate);

            const float pan = spread * pos;                       // -1..1
            const float angle = (pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
            panL[(size_t) i] = std::cos (angle) * juce::MathConstants<float>::sqrt2;
            panR[(size_t) i] = std::sin (angle) * juce::MathConstants<float>::sqrt2;
        }
    }

    void process (Wave wave, juce::Random& rng, float& outL, float& outR)
    {
        float l = 0.0f, r = 0.0f;

        for (int i = 0; i < voices; ++i)
        {
            auto& p = phases[(size_t) i];
            const float dt = incs[(size_t) i];
            float v = 0.0f;

            switch (wave)
            {
                case Wave::Saw:
                    v = 2.0f * p - 1.0f - polyBlep (p, dt);
                    break;
                case Wave::Square:
                    v = p < 0.5f ? 1.0f : -1.0f;
                    v += polyBlep (p, dt);
                    v -= polyBlep (std::fmod (p + 0.5f, 1.0f), dt);
                    break;
                case Wave::Triangle:
                    v = 1.0f - 4.0f * std::abs (p - 0.5f);
                    break;
                case Wave::Sine:
                    v = std::sin (twoPi * p);
                    break;
                case Wave::Noise:
                    v = rng.nextFloat() * 2.0f - 1.0f;
                    break;
            }

            p += dt;
            if (p >= 1.0f) p -= 1.0f;

            l += v * panL[(size_t) i];
            r += v * panR[(size_t) i];
        }

        outL = l * gain;
        outR = r * gain;
    }

private:
    static float polyBlep (float t, float dt) noexcept
    {
        if (dt <= 0.0f) return 0.0f;
        if (t < dt)        { t /= dt;               return t + t - t * t - 1.0f; }
        if (t > 1.0f - dt) { t = (t - 1.0f) / dt;   return t * t + t + t + 1.0f; }
        return 0.0f;
    }

    std::array<float, maxUnison> phases {}, incs {}, panL {}, panR {};
    int voices = 1;
    float gain = 1.0f;
};

//==============================================================================
// Stereo zero-delay-feedback state variable filter (Cytomic / Simper design).
//==============================================================================
class SVFilter
{
public:
    enum Mode { LowPass = 0, BandPass, HighPass };

    void reset() { ic1 = { 0.0f, 0.0f }; ic2 = { 0.0f, 0.0f }; }

    void set (float cutoffHz, float resonance01, double sampleRate)
    {
        const float fc = juce::jlimit (20.0f, (float) (sampleRate * 0.45), cutoffHz);
        g = std::tan (juce::MathConstants<float>::pi * fc / (float) sampleRate);
        k = 2.0f - 1.96f * juce::jlimit (0.0f, 1.0f, resonance01);
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }

    float process (float x, int ch, Mode mode) noexcept
    {
        auto& s1 = ic1[(size_t) ch];
        auto& s2 = ic2[(size_t) ch];
        const float v3 = x - s2;
        const float v1 = a1 * s1 + a2 * v3;
        const float v2 = s2 + a2 * s1 + a3 * v3;
        s1 = 2.0f * v1 - s1;
        s2 = 2.0f * v2 - s2;

        switch (mode)
        {
            case BandPass: return v1;
            case HighPass: return x - k * v1 - v2;
            case LowPass:
            default:       return v2;
        }
    }

private:
    std::array<float, 2> ic1 {}, ic2 {};
    float g = 0.0f, k = 2.0f, a1 = 0.0f, a2 = 0.0f, a3 = 0.0f;
};

//==============================================================================
// Audio held by the sample layer. Shared read-only between voices.
//==============================================================================
struct SampleData
{
    juce::AudioBuffer<float> buffer;   // 1 or 2 channels
    double sampleRate = 48000.0;
    int loopStart = 0;                 // where the seamless part begins, for held instruments
    juce::String name;
};

using SamplePtr = std::shared_ptr<const SampleData>;

//==============================================================================
// Built-in samples, generated at start-up so the plugin works with no files.
// All are tuned to middle C (MIDI note 60).
//==============================================================================
namespace builtin
{
    constexpr double sr = 48000.0;
    constexpr double c4 = 261.6255653;

    inline SamplePtr makeBell()
    {
        auto d = std::make_shared<SampleData>();
        d->name = "Glass Bell";
        d->sampleRate = sr;
        const int n = (int) (sr * 3.0);
        d->buffer.setSize (1, n);
        auto* w = d->buffer.getWritePointer (0);

        // Inharmonic partials: ratio, level, decay time (s)
        const float partials[][3] = { { 1.0f, 1.0f, 2.5f }, { 2.0f, 0.5f, 1.6f }, { 2.76f, 0.35f, 1.1f },
                                      { 5.40f, 0.2f, 0.6f }, { 8.93f, 0.12f, 0.35f }, { 13.34f, 0.06f, 0.2f } };
        for (int i = 0; i < n; ++i)
        {
            const double t = i / sr;
            double s = 0.0;
            for (auto& p : partials)
                s += p[1] * std::exp (-t / p[2]) * std::sin (2.0 * juce::MathConstants<double>::pi * c4 * p[0] * t);
            const double attack = juce::jmin (1.0, t / 0.002);
            w[i] = (float) (0.4 * s * attack);
        }
        return d;
    }

    inline SamplePtr makePluck()
    {
        // Karplus-Strong plucked string
        auto d = std::make_shared<SampleData>();
        d->name = "Nylon Pluck";
        d->sampleRate = sr;
        const int n = (int) (sr * 2.5);
        d->buffer.setSize (1, n);
        auto* w = d->buffer.getWritePointer (0);

        const double delay = sr / c4 - 0.5;   // the averaging filter adds the other half sample
        const int len = (int) std::ceil (delay);
        const float frac = (float) (len - delay);
        std::vector<float> line ((size_t) len + 2);
        juce::Random rng (1234);
        for (auto& v : line) v = rng.nextFloat() * 2.0f - 1.0f;

        int pos = 0;
        float prev = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            const int next = (pos + 1) % len;
            const float delayed = line[(size_t) pos] * (1.0f - frac) + line[(size_t) next] * frac;
            const float filtered = 0.996f * 0.5f * (delayed + prev);
            prev = delayed;
            line[(size_t) pos] = filtered;
            pos = next;
            w[i] = 0.6f * filtered;
        }
        return d;
    }

    inline SamplePtr makePad()
    {
        // Additive "airy choir" pad. Exactly 523 cycles of 261.5 Hz in 2 s so it loops seamlessly.
        auto d = std::make_shared<SampleData>();
        d->name = "Air Pad";
        d->sampleRate = sr;
        const int n = (int) (sr * 2.0);
        const double f0 = 261.5;
        d->buffer.setSize (2, n);
        juce::Random rng (99);

        for (int ch = 0; ch < 2; ++ch)
        {
            auto* w = d->buffer.getWritePointer (ch);
            std::fill (w, w + n, 0.0f);

            for (int h = 1; h <= 24; ++h)
            {
                // Formant-like weighting: peaks around harmonics 3 and 9 ("ah" vowel)
                const double formant = 0.6 * std::exp (-std::pow ((h - 3.0) / 2.0, 2.0))
                                     + 0.35 * std::exp (-std::pow ((h - 9.0) / 3.0, 2.0)) + 0.05 / h;
                const double phase = rng.nextDouble() * 2.0 * juce::MathConstants<double>::pi;
                // Slow amplitude shimmer: integer number of cycles over the loop keeps it seamless
                const int shimmerCycles = 1 + rng.nextInt (3);
                const double shimmerPhase = rng.nextDouble() * 6.28;

                for (int i = 0; i < n; ++i)
                {
                    const double t = i / sr;
                    const double shimmer = 0.75 + 0.25 * std::sin (2.0 * juce::MathConstants<double>::pi * shimmerCycles * t / 2.0 + shimmerPhase);
                    w[i] += (float) (formant * shimmer * std::sin (2.0 * juce::MathConstants<double>::pi * f0 * h * t + phase));
                }
            }
            d->buffer.applyGain (ch, 0, n, 0.5f / juce::jmax (0.001f, d->buffer.getMagnitude (ch, 0, n)));
        }
        return d;
    }
}
} // namespace fh
