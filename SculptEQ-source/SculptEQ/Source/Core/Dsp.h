// SculptEQ DSP core. Header-only, no JUCE dependency, so it can be unit-tested stand-alone.
#pragma once

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <vector>

namespace sculpt
{
constexpr int kMaxNodes = 32;
constexpr double kMinFreq = 20.0;
constexpr double kMaxFreq = 20000.0;
constexpr double kPi = 3.14159265358979323846;

struct Node
{
    float freq = 1000.0f;
    float gainDb = 0.0f;
};

//==============================================================================
// Radix-2 complex FFT (double precision). inverse() includes the 1/N scale.
class FFT
{
public:
    using cd = std::complex<double>;

    explicit FFT (int size) : n (size), rev ((size_t) size), tw ((size_t) size / 2)
    {
        int bits = 0;
        while ((1 << bits) < n) ++bits;
        for (int i = 0; i < n; ++i)
        {
            int r = 0;
            for (int b = 0; b < bits; ++b)
                if (i & (1 << b)) r |= 1 << (bits - 1 - b);
            rev[(size_t) i] = r;
        }
        for (int k = 0; k < n / 2; ++k)
            tw[(size_t) k] = std::polar (1.0, -2.0 * kPi * k / n);
    }

    int size() const { return n; }
    void forward (cd* d) const { run (d, false); }
    void inverse (cd* d) const { run (d, true); }

private:
    void run (cd* d, bool inv) const
    {
        for (int i = 0; i < n; ++i)
            if (i < rev[(size_t) i]) std::swap (d[i], d[rev[(size_t) i]]);

        for (int len = 2; len <= n; len <<= 1)
        {
            const int half = len / 2, step = n / len;
            for (int i = 0; i < n; i += len)
                for (int j = 0; j < half; ++j)
                {
                    cd w = tw[(size_t) (j * step)];
                    if (inv) w = std::conj (w);
                    const cd u = d[i + j];
                    const cd v = d[i + j + half] * w;
                    d[i + j] = u + v;
                    d[i + j + half] = u - v;
                }
        }
        if (inv)
        {
            const double s = 1.0 / n;
            for (int i = 0; i < n; ++i) d[i] *= s;
        }
    }

    int n;
    std::vector<int> rev;
    std::vector<cd> tw;
};

//==============================================================================
// Spline through the nodes, evaluated in (log2 frequency, dB) space.
//  Monotone : Fritsch-Butland PCHIP. Never overshoots between nodes.
//  Flowing  : Catmull-Rom style tangents. Smoother, may overshoot slightly.
class Curve
{
public:
    enum class Shape { Monotone = 0, Flowing = 1 };

    void set (std::vector<Node> nodes, Shape shape)
    {
        std::sort (nodes.begin(), nodes.end(), [] (const Node& a, const Node& b) { return a.freq < b.freq; });
        xs.clear(); ys.clear();
        for (auto& nd : nodes)
        {
            const double x = std::log2 (std::clamp ((double) nd.freq, 1.0, 96000.0));
            if (! xs.empty() && x - xs.back() < 1.0e-4) continue;
            xs.push_back (x);
            ys.push_back ((double) nd.gainDb);
        }

        const size_t n = xs.size();
        m.assign (n, 0.0);
        if (n < 2) return;

        std::vector<double> h (n - 1), d (n - 1);
        for (size_t i = 0; i + 1 < n; ++i)
        {
            h[i] = xs[i + 1] - xs[i];
            d[i] = (ys[i + 1] - ys[i]) / h[i];
        }

        for (size_t i = 1; i + 1 < n; ++i)
        {
            if (shape == Shape::Monotone)
            {
                if (d[i - 1] * d[i] <= 0.0) { m[i] = 0.0; continue; }
                const double w1 = 2.0 * h[i] + h[i - 1], w2 = h[i] + 2.0 * h[i - 1];
                m[i] = (w1 + w2) / (w1 / d[i - 1] + w2 / d[i]);
            }
            else
            {
                m[i] = (ys[i + 1] - ys[i - 1]) / (xs[i + 1] - xs[i - 1]);
            }
        }
        // End tangents stay at zero: the curve eases flat into the first and last node.
    }

    bool empty() const { return xs.empty(); }

    double dbAt (double freq) const
    {
        const size_t n = xs.size();
        if (n == 0) return 0.0;
        const double x = std::log2 (std::max (freq, 1.0));
        if (x <= xs.front()) return ys.front();
        if (x >= xs.back()) return ys.back();

        const size_t i = (size_t) (std::upper_bound (xs.begin(), xs.end(), x) - xs.begin()) - 1;
        const double h = xs[i + 1] - xs[i];
        const double t = (x - xs[i]) / h, t2 = t * t, t3 = t2 * t;
        return (2 * t3 - 3 * t2 + 1) * ys[i] + (t3 - 2 * t2 + t) * h * m[i]
             + (-2 * t3 + 3 * t2) * ys[i + 1] + (t3 - t2) * h * m[i + 1];
    }

private:
    std::vector<double> xs, ys, m;
};

//==============================================================================
struct Shaping
{
    double depth = 1.0;        // 0..2, scales the whole curve
    double tiltDbPerOct = 0.0; // pivot at 1 kHz
};

inline double totalDb (const Curve& c, const Shaping& s, double freq)
{
    const double f = std::clamp (freq, kMinFreq, kMaxFreq);
    return s.depth * c.dbAt (freq) + s.tiltDbPerOct * std::log2 (f / 1000.0);
}

struct DesignSpec
{
    int taps = 8192;               // power of two
    double sampleRate = 48000.0;
    bool minimumPhase = false;
    Shaping shaping;
    bool autoGain = false;
    double extraGainDb = 0.0;
};

struct DesignResult
{
    std::vector<float> ir;
    double autoGainDb = 0.0;
    int latencySamples = 0;
};

// Mean of the shaped curve over 20 Hz - 20 kHz on a log axis, negated.
inline double computeAutoGainDb (const Curve& c, const Shaping& s, double sampleRate)
{
    const double hi = std::min (kMaxFreq, 0.45 * sampleRate);
    const int steps = 256;
    double sum = 0.0;
    for (int i = 0; i < steps; ++i)
    {
        const double f = kMinFreq * std::pow (hi / kMinFreq, (i + 0.5) / steps);
        sum += totalDb (c, s, f);
    }
    return -sum / steps;
}

inline DesignResult designIR (const Curve& curve, const DesignSpec& spec)
{
    DesignResult res;
    const int taps = spec.taps;
    const int M = spec.minimumPhase ? taps * 4 : taps * 2; // design grid, bigger than the FIR to limit time aliasing
    const FFT fft (M);
    using cd = std::complex<double>;

    res.autoGainDb = spec.autoGain ? computeAutoGainDb (curve, spec.shaping, spec.sampleRate) : 0.0;
    const double offset = res.autoGainDb + spec.extraGainDb;

    std::vector<double> mag ((size_t) M / 2 + 1);
    for (int k = 0; k <= M / 2; ++k)
    {
        const double f = (double) k * spec.sampleRate / M;
        mag[(size_t) k] = std::pow (10.0, (totalDb (curve, spec.shaping, f) + offset) / 20.0);
    }

    std::vector<cd> buf ((size_t) M);
    res.ir.assign ((size_t) taps, 0.0f);

    if (! spec.minimumPhase)
    {
        for (int k = 0; k < M; ++k)
            buf[(size_t) k] = cd (mag[(size_t) std::min (k, M - k)], 0.0);
        fft.inverse (buf.data());

        for (int n = 0; n < taps; ++n)
        {
            const double w = 0.5 - 0.5 * std::cos (2.0 * kPi * n / taps); // Hann, centred on taps/2
            const int idx = ((n - taps / 2) % M + M) % M;
            res.ir[(size_t) n] = (float) (buf[(size_t) idx].real() * w);
        }
        res.latencySamples = taps / 2;
    }
    else
    {
        // Homomorphic (cepstral) minimum-phase reconstruction.
        for (int k = 0; k < M; ++k)
            buf[(size_t) k] = cd (std::log (mag[(size_t) std::min (k, M - k)]), 0.0);
        fft.inverse (buf.data());                       // real cepstrum
        for (int n = 1; n < M / 2; ++n) buf[(size_t) n] *= 2.0;
        for (int n = M / 2 + 1; n < M; ++n) buf[(size_t) n] = 0.0;
        fft.forward (buf.data());                       // log spectrum, minimum-phase
        for (auto& v : buf) v = std::exp (v);
        fft.inverse (buf.data());                       // impulse response

        const int fade = taps / 8;
        for (int n = 0; n < taps; ++n)
        {
            double w = 1.0;
            if (n >= taps - fade)
                w = 0.5 + 0.5 * std::cos (kPi * (n - (taps - fade)) / (double) fade);
            res.ir[(size_t) n] = (float) (buf[(size_t) n].real() * w);
        }
        res.latencySamples = 0;
    }
    return res;
}

//==============================================================================
// Magnitude spectrum (dBFS, sine of amplitude A reads 20*log10(A)) of a Hann-windowed block.
class SpectrumEstimator
{
public:
    explicit SpectrumEstimator (int size = 8192) : fft (size), win ((size_t) size), buf ((size_t) size)
    {
        for (int i = 0; i < size; ++i)
            win[(size_t) i] = 0.5 - 0.5 * std::cos (2.0 * kPi * i / size);
    }

    int size() const { return fft.size(); }
    int numBins() const { return fft.size() / 2 + 1; }

    void compute (const float* samples, float* outDb)
    {
        const int N = fft.size();
        for (int i = 0; i < N; ++i)
            buf[(size_t) i] = std::complex<double> (samples[i] * win[(size_t) i], 0.0);
        fft.forward (buf.data());
        const double norm = 4.0 / N;
        for (int k = 0; k <= N / 2; ++k)
            outDb[k] = (float) (20.0 * std::log10 (std::abs (buf[(size_t) k]) * norm + 1.0e-9));
    }

private:
    FFT fft;
    std::vector<double> win;
    std::vector<std::complex<double>> buf;
};

//==============================================================================
inline const char* noteName (double freq, int* cents = nullptr)
{
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const double midi = 69.0 + 12.0 * std::log2 (std::max (freq, 1.0) / 440.0);
    const int nearest = (int) std::lround (midi);
    if (cents != nullptr) *cents = (int) std::lround ((midi - nearest) * 100.0);
    return names[((nearest % 12) + 12) % 12];
}

inline int noteOctave (double freq)
{
    const int nearest = (int) std::lround (69.0 + 12.0 * std::log2 (std::max (freq, 1.0) / 440.0));
    return nearest / 12 - 1 - (nearest < 0 && nearest % 12 != 0 ? 1 : 0);
}

inline double snapToNote (double freq)
{
    const double midi = std::round (69.0 + 12.0 * std::log2 (std::max (freq, 1.0) / 440.0));
    return 440.0 * std::pow (2.0, (midi - 69.0) / 12.0);
}

} // namespace sculpt
