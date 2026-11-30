#pragma once
// Bass Saucener DSP building blocks. No JUCE dependency, so these can be tested on their own.

#include <algorithm>
#include <cmath>
#include <vector>

namespace saucener
{
constexpr double kPi = 3.14159265358979323846;

inline float dbToGain (float db) noexcept { return std::pow (10.0f, db / 20.0f); }

// ---------------------------------------------------------------- biquad (RBJ cookbook)
struct BiquadCoeffs
{
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
};

inline BiquadCoeffs normalise (double b0, double b1, double b2, double a0, double a1, double a2) noexcept
{
    return { b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0 };
}

inline BiquadCoeffs makeHighpass (double fs, double f, double q) noexcept
{
    f = std::clamp (f, 1.0, fs * 0.45);
    const double w0 = 2.0 * kPi * f / fs, c = std::cos (w0), alpha = std::sin (w0) / (2.0 * q);
    return normalise ((1.0 + c) * 0.5, -(1.0 + c), (1.0 + c) * 0.5, 1.0 + alpha, -2.0 * c, 1.0 - alpha);
}

inline BiquadCoeffs makeLowpass (double fs, double f, double q) noexcept
{
    f = std::clamp (f, 1.0, fs * 0.45);
    const double w0 = 2.0 * kPi * f / fs, c = std::cos (w0), alpha = std::sin (w0) / (2.0 * q);
    return normalise ((1.0 - c) * 0.5, 1.0 - c, (1.0 - c) * 0.5, 1.0 + alpha, -2.0 * c, 1.0 - alpha);
}

inline BiquadCoeffs makePeaking (double fs, double f, double q, double gainDb) noexcept
{
    f = std::clamp (f, 1.0, fs * 0.45);
    const double A = std::pow (10.0, gainDb / 40.0);
    const double w0 = 2.0 * kPi * f / fs, c = std::cos (w0), alpha = std::sin (w0) / (2.0 * q);
    return normalise (1.0 + alpha * A, -2.0 * c, 1.0 - alpha * A, 1.0 + alpha / A, -2.0 * c, 1.0 - alpha / A);
}

struct Biquad
{
    BiquadCoeffs c;
    double z1 = 0.0, z2 = 0.0;

    void reset() noexcept { z1 = z2 = 0.0; }

    float process (float x) noexcept // transposed direct form II
    {
        const double y = c.b0 * x + z1;
        z1 = c.b1 * x - c.a1 * y + z2;
        z2 = c.b2 * x - c.a2 * y;
        return (float) y;
    }
};

// magnitude of a biquad at frequency f (for tests)
inline double magnitudeAt (const BiquadCoeffs& k, double fs, double f) noexcept
{
    const double w = 2.0 * kPi * f / fs;
    const double cw = std::cos (w), sw = std::sin (w), c2 = std::cos (2 * w), s2 = std::sin (2 * w);
    const double nr = k.b0 + k.b1 * cw + k.b2 * c2, ni = -(k.b1 * sw + k.b2 * s2);
    const double dr = 1.0 + k.a1 * cw + k.a2 * c2, di = -(k.a1 * sw + k.a2 * s2);
    return std::sqrt ((nr * nr + ni * ni) / (dr * dr + di * di));
}

// ---------------------------------------------------------------- one-pole parameter smoothing
struct Smoothed
{
    float cur = 0.0f, target = 0.0f, coeff = 1.0f;

    void prepare (double fs, double ms) noexcept
    {
        coeff = 1.0f - std::exp (-1.0f / (float) (0.001 * ms * fs));
    }
    void setImmediate (float v) noexcept { cur = target = v; }
    void setTarget (float v) noexcept { target = v; }
    float next() noexcept
    {
        cur += (target - cur) * coeff;
        return cur;
    }
};

// ---------------------------------------------------------------- saturation
// tanh soft clip with pre-gain, blended with the dry signal.
// "mix" here is the combined wet amount (see note in README: FL slot mix * Fast Dist mix).
inline float saturate (float x, float preGain, float mix) noexcept
{
    const float y = std::tanh (x * preGain);
    return x + (y - x) * mix;
}

// ---------------------------------------------------------------- fractional delay (linear interp)
struct FractionalDelay
{
    std::vector<float> buf;
    int mask = 0, w = 0;

    void prepare (int maxSamples)
    {
        int n = 1;
        while (n < maxSamples + 4)
            n <<= 1;
        buf.assign ((size_t) n, 0.0f);
        mask = n - 1;
        w = 0;
    }

    void reset()
    {
        std::fill (buf.begin(), buf.end(), 0.0f);
        w = 0;
    }

    float process (float x, float delaySamples) noexcept
    {
        buf[(size_t) w] = x;
        const float rp = (float) w - delaySamples;
        const int i0 = (int) std::floor (rp);
        const float frac = rp - (float) i0;
        const float a = buf[(size_t) (i0 & mask)];
        const float b = buf[(size_t) ((i0 + 1) & mask)];
        w = (w + 1) & mask;
        return a + (b - a) * frac;
    }
};

// ---------------------------------------------------------------- stereo phase offset
// Negative ms = delay the left channel, positive ms = delay the right channel.
struct PhaseWidener
{
    FractionalDelay dl, dr;
    Smoothed ms;
    double fs = 44100.0;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        const int maxSamples = (int) std::ceil (0.012 * sampleRate);
        dl.prepare (maxSamples);
        dr.prepare (maxSamples);
        ms.prepare (sampleRate, 25.0);
    }

    void reset (float startMs)
    {
        dl.reset();
        dr.reset();
        ms.setImmediate (startMs);
    }

    void setMs (float v) noexcept { ms.setTarget (v); }

    void process (float& l, float& r) noexcept
    {
        const float t = ms.next();
        const float d = std::fabs (t) * 0.001f * (float) fs;
        l = dl.process (l, t < 0.0f ? d : 0.0f);
        r = dr.process (r, t > 0.0f ? d : 0.0f);
    }
};

} // namespace saucener
