// Standalone DSP checks. Build:  g++ -std=c++17 -O1 -Wall tests/test_dsp.cpp -o dsp_tests && ./dsp_tests
#include "../Source/SaucenerDSP.h"
#include <cstdio>
#include <cstdlib>

using namespace saucener;

static int failures = 0;

static void check (bool ok, const char* name, double value)
{
    std::printf ("%s  %-52s %.4f\n", ok ? "PASS" : "FAIL", name, value);
    if (! ok)
        ++failures;
}

static double db (double x) { return 20.0 * std::log10 (x); }

int main()
{
    const double fs = 48000.0;

    // 4th-order Butterworth high-pass at 25 Hz: -3 dB at 25 Hz, flat well above, steep below
    {
        const auto a = makeHighpass (fs, 25.0, 0.5412), b = makeHighpass (fs, 25.0, 1.3066);
        auto mag = [&] (double f) { return magnitudeAt (a, fs, f) * magnitudeAt (b, fs, f); };
        check (std::fabs (db (mag (25.0)) + 3.01) < 0.1, "HP25 is -3 dB at 25 Hz", db (mag (25.0)));
        check (std::fabs (db (mag (400.0))) < 0.05, "HP25 is flat at 400 Hz", db (mag (400.0)));
        check (db (mag (12.5)) < -20.0, "HP25 attenuates 12.5 Hz by > 20 dB", db (mag (12.5)));
    }

    // mud cut: -5.5 dB at the centre, ~0 dB far away
    {
        const auto m = makePeaking (fs, 330.0, 0.8, -5.5);
        check (std::fabs (db (magnitudeAt (m, fs, 330.0)) + 5.5) < 0.05, "Mud cut is -5.5 dB at 330 Hz", db (magnitudeAt (m, fs, 330.0)));
        check (std::fabs (db (magnitudeAt (m, fs, 8000.0))) < 0.3, "Mud cut leaves 8 kHz alone", db (magnitudeAt (m, fs, 8000.0)));
    }

    // fractional delay: 3.7 ms at 48 kHz = 177.6 samples
    {
        FractionalDelay d;
        d.prepare (1024);
        const float delay = (float) (0.0037 * fs);
        double centroid = 0.0, total = 0.0;
        for (int i = 0; i < 400; ++i)
        {
            const float y = d.process (i == 0 ? 1.0f : 0.0f, delay);
            centroid += (double) i * y;
            total += y;
        }
        check (std::fabs (total - 1.0) < 1e-4, "Delay keeps unit energy for an impulse", total);
        check (std::fabs (centroid / total - 177.6) < 0.05, "Delay of 3.7 ms lands at sample 177.6", centroid / total);
    }

    // widener at 0 ms is transparent
    {
        PhaseWidener w;
        w.prepare (fs);
        w.reset (0.0f);
        w.setMs (0.0f);
        float maxErr = 0.0f;
        for (int i = 0; i < 2000; ++i)
        {
            const float x = std::sin (0.01f * (float) i);
            float l = x, r = -x;
            w.process (l, r);
            maxErr = std::max (maxErr, std::max (std::fabs (l - x), std::fabs (r + x)));
        }
        check (maxErr < 1e-6f, "Widener at 0 ms passes audio unchanged", maxErr);
    }

    // widener: negative ms delays LEFT only
    {
        PhaseWidener w;
        w.prepare (fs);
        w.reset (-3.7f);
        int firstL = -1, firstR = -1;
        for (int i = 0; i < 400; ++i)
        {
            float l = i == 0 ? 1.0f : 0.0f, r = l;
            w.process (l, r);
            if (firstL < 0 && l > 0.3f) firstL = i;
            if (firstR < 0 && r > 0.3f) firstR = i;
        }
        check (firstR == 0 && firstL > 170 && firstL < 185, "-3.7 ms delays left only (~177 samples)", (double) firstL);
    }

    // the two stage mix collapses to one effective mix: (slot mix) * (Fast Dist mix)
    {
        const float x = 0.4f, g = 6.0f, sauce = 0.65f, slot = 0.60f;
        const float y = std::tanh (x * g);
        const float distOut = x * (1 - sauce) + y * sauce;
        const float twoStage = x * (1 - slot) + distOut * slot;
        const float oneStage = saturate (x, g, sauce * slot);
        check (std::fabs (twoStage - oneStage) < 1e-6f, "65% x 60% mix equals one 39% mix", std::fabs (twoStage - oneStage));
    }

    // saturation is bounded and DC free
    {
        double sum = 0.0;
        float peak = 0.0f;
        for (int i = 0; i < 48000; ++i)
        {
            const float x = 0.9f * std::sin (2.0f * (float) kPi * 55.0f * (float) i / 48000.0f);
            const float y = saturate (x, dbToGain (18.0f), 1.0f);
            sum += y;
            peak = std::max (peak, std::fabs (y));
        }
        check (peak <= 1.0f, "Saturator output never exceeds 1.0", peak);
        check (std::fabs (sum / 48000.0) < 1e-3, "Saturator adds no DC offset", sum / 48000.0);
    }

    std::printf (failures == 0 ? "\nAll checks passed\n" : "\n%d check(s) FAILED\n", failures);
    return failures == 0 ? 0 : 1;
}
