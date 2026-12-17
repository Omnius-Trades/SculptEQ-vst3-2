// Stand-alone numerical test of the DSP core: g++ -O2 -std=c++17 dsp_test.cpp -o dsp_test
#include "../Source/Core/Dsp.h"
#include <cstdio>

using namespace sculpt;

static int failures = 0;
#define CHECK(cond, ...) do { if (! (cond)) { ++failures; std::printf ("  FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

// Frequency response (dB) of an FIR at a given frequency, via direct DFT sum.
static double responseDb (const std::vector<float>& ir, double f, double sr)
{
    std::complex<double> acc = 0.0;
    for (size_t n = 0; n < ir.size(); ++n)
        acc += (double) ir[n] * std::polar (1.0, -2.0 * kPi * f * (double) n / sr);
    return 20.0 * std::log10 (std::abs (acc) + 1e-12);
}

static std::vector<Node> testNodes()
{
    return { { 60, 4 }, { 250, -3 }, { 1000, 0 }, { 3500, 5 }, { 9000, -6 }, { 16000, 3 } };
}

static void testCurve()
{
    std::printf ("curve\n");
    Curve c; c.set (testNodes(), Curve::Shape::Monotone);
    for (auto& n : testNodes())
        CHECK (std::abs (c.dbAt (n.freq) - n.gainDb) < 1e-6, "node %.0f Hz not interpolated: %f", n.freq, c.dbAt (n.freq));
    // Monotone must not overshoot between 3500 (+5) and 9000 (-6)
    for (double f = 3500; f <= 9000; f *= 1.02)
        CHECK (c.dbAt (f) <= 5.0 + 1e-9 && c.dbAt (f) >= -6.0 - 1e-9, "overshoot at %.0f", f);
    CHECK (std::abs (c.dbAt (10) - 4.0) < 1e-9, "flat extrapolation low");
    CHECK (std::abs (c.dbAt (22000) - 3.0) < 1e-9, "flat extrapolation high");
    Curve e; e.set ({}, Curve::Shape::Flowing);
    CHECK (e.dbAt (1000) == 0.0, "empty curve is flat");
}

static void testDesign (bool minPhase, int taps, double sr, double tolDb)
{
    std::printf ("design %s taps=%d sr=%.0f\n", minPhase ? "min-phase" : "linear-phase", taps, sr);
    for (auto shape : { Curve::Shape::Monotone, Curve::Shape::Flowing })
    {
        Curve c; c.set (testNodes(), shape);
        DesignSpec s; s.taps = taps; s.sampleRate = sr; s.minimumPhase = minPhase;
        auto r = designIR (c, s);

        CHECK ((int) r.ir.size() == taps, "ir length");
        CHECK (r.latencySamples == (minPhase ? 0 : taps / 2), "latency %d", r.latencySamples);

        double worst = 0.0, worstF = 0.0;
        for (double f = 200.0; f <= 18000.0; f *= 1.07)
        {
            const double err = std::abs (responseDb (r.ir, f, sr) - totalDb (c, s.shaping, f));
            if (err > worst) { worst = err; worstF = f; }
        }
        std::printf ("  shape %d worst error 200Hz-18kHz: %.3f dB @ %.0f Hz\n", (int) shape, worst, worstF);
        CHECK (worst < tolDb, "response error %.3f dB too large", worst);

        if (! minPhase)
        {
            double asym = 0.0;
            for (int n = 1; n < taps; ++n) asym = std::max (asym, (double) std::abs (r.ir[(size_t) (taps / 2 + n) % taps == 0 ? 0 : (size_t) std::min (taps / 2 + n, taps - 1)] - r.ir[(size_t) std::max (taps / 2 - n, 0)]));
            CHECK (asym < 1e-5, "IR not symmetric (%g)", asym);
        }
        else
        {
            double early = 0, total = 0;
            for (int n = 0; n < taps; ++n) { const double e = (double) r.ir[(size_t) n] * r.ir[(size_t) n]; total += e; if (n < taps / 8) early += e; }
            CHECK (early / total > 0.95, "min-phase energy not front-loaded (%.3f)", early / total);
        }
    }

    // Tilt + depth + autogain
    Curve c; c.set (testNodes(), Curve::Shape::Monotone);
    DesignSpec s; s.taps = taps; s.sampleRate = sr; s.minimumPhase = minPhase; s.shaping.depth = 0.5; s.shaping.tiltDbPerOct = 0.5; s.autoGain = true;
    auto r = designIR (c, s);
    double worst = 0;
    for (double f = 300.0; f <= 15000.0; f *= 1.09)
        worst = std::max (worst, std::abs (responseDb (r.ir, f, sr) - (totalDb (c, s.shaping, f) + r.autoGainDb)));
    std::printf ("  depth/tilt/autogain worst error: %.3f dB, autogain %.2f dB\n", worst, r.autoGainDb);
    CHECK (worst < tolDb, "shaped response error %.3f", worst);

    // Flat curve -> unit impulse (delayed by latency)
    Curve flat; flat.set ({ { 100, 0 }, { 1000, 0 } }, Curve::Shape::Monotone);
    DesignSpec fs; fs.taps = taps; fs.sampleRate = sr; fs.minimumPhase = minPhase;
    auto fr = designIR (flat, fs);
    const int peak = (int) (std::max_element (fr.ir.begin(), fr.ir.end()) - fr.ir.begin());
    CHECK (peak == fr.latencySamples, "flat peak at %d expected %d", peak, fr.latencySamples);
    CHECK (std::abs (fr.ir[(size_t) peak] - (minPhase ? 1.0f : 1.0f)) < 1e-3f, "flat peak amplitude %f", fr.ir[(size_t) peak]);
}

static void testSpectrum()
{
    std::printf ("spectrum estimator\n");
    const int N = 8192; const double sr = 48000.0;
    std::vector<float> x ((size_t) N); std::vector<float> db ((size_t) N / 2 + 1);
    const int bin = 400; const double f = bin * sr / N;
    for (int i = 0; i < N; ++i) x[(size_t) i] = 0.5f * (float) std::sin (2 * kPi * f * i / sr);
    SpectrumEstimator est (N); est.compute (x.data(), db.data());
    const int pk = (int) (std::max_element (db.begin(), db.end()) - db.begin());
    CHECK (pk == bin, "peak bin %d", pk);
    CHECK (std::abs (db[(size_t) pk] - 20 * std::log10 (0.5)) < 0.1, "level %.2f dB", db[(size_t) pk]);
}

static void testNotes()
{
    std::printf ("notes\n");
    int cents = 0;
    CHECK (std::string (noteName (440.0, &cents)) == "A" && cents == 0 && noteOctave (440.0) == 4, "A4");
    CHECK (std::string (noteName (261.63, &cents)) == "C" && noteOctave (261.63) == 4, "C4");
    CHECK (std::abs (snapToNote (445.0) - 440.0) < 1e-9, "snap");
}

int main()
{
    testCurve();
    testDesign (false, 4096, 44100.0, 0.6);
    testDesign (false, 16384, 96000.0, 0.6);
    testDesign (true, 4096, 48000.0, 0.6);
    testSpectrum();
    testNotes();
    std::printf (failures == 0 ? "ALL PASSED\n" : "%d FAILURES\n", failures);
    return failures != 0;
}
