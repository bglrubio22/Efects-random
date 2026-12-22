#pragma once

#include <JuceHeader.h>
#include <cmath>
#include <vector>

namespace jeyb
{
using Buffer = juce::AudioBuffer<float>;

inline float dbToGain (float db) { return std::pow (10.0f, db / 20.0f); }

inline float hermite (const float* d, int n, double pos)
{
    const auto i = (int) std::floor (pos);
    const auto f = (float) (pos - i);
    auto at = [d, n] (int k) { return k >= 0 && k < n ? d[k] : 0.0f; };
    const float a = at (i - 1), b = at (i), c = at (i + 1), e = at (i + 2);
    const float c1 = 0.5f * (c - a);
    const float c2 = a - 2.5f * b + 2.0f * c - 0.5f * e;
    const float c3 = 0.5f * (e - a) + 1.5f * (b - c);
    return ((c3 * f + c2) * f + c1) * f + b;
}

// Filtro de segundo orden (formulas RBJ)
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

    float process (float x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return (float) y;
    }

    void lowPass (double sr, double f, double q = 0.7071)  { set (sr, f, q, false); }
    void highPass (double sr, double f, double q = 0.7071) { set (sr, f, q, true); }

    void peak (double sr, double f, double q, double db)
    {
        const double A = std::pow (10.0, db / 40.0), w = omega (sr, f), al = std::sin (w) / (2 * q), c = std::cos (w);
        const double a0 = 1 + al / A;
        b0 = (1 + al * A) / a0; b1 = -2 * c / a0; b2 = (1 - al * A) / a0; a1 = b1; a2 = (1 - al / A) / a0;
    }

private:
    static double omega (double sr, double f)
    {
        return juce::MathConstants<double>::twoPi * juce::jlimit (10.0, sr * 0.47, f) / sr;
    }

    void set (double sr, double f, double q, bool hp)
    {
        const double w = omega (sr, f), c = std::cos (w), al = std::sin (w) / (2 * q), a0 = 1 + al;
        b1 = (hp ? -(1 + c) : 1 - c) / a0;
        b0 = (hp ? (1 + c) : (1 - c)) * 0.5 / a0;
        b2 = b0; a1 = -2 * c / a0; a2 = (1 - al) / a0;
    }
};

inline void filterBuffer (Buffer& b, Biquad proto)
{
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
    {
        auto f = proto;
        auto* d = b.getWritePointer (ch);
        for (int i = 0; i < b.getNumSamples(); ++i)
            d[i] = f.process (d[i]);
    }
}

// Copia un tramo; lo que cae fuera del origen queda en silencio
inline Buffer slice (const Buffer& src, juce::int64 start, int len)
{
    Buffer out (2, juce::jmax (1, len));
    out.clear();
    const auto from = juce::jmax ((juce::int64) 0, start);
    const auto to = juce::jmin ((juce::int64) src.getNumSamples(), start + len);
    if (to > from)
        for (int ch = 0; ch < 2; ++ch)
            out.copyFrom (ch, (int) (from - start), src, juce::jmin (ch, src.getNumChannels() - 1), (int) from, (int) (to - from));
    return out;
}

inline float bufferRms (const Buffer& b, int start, int n)
{
    n = juce::jmin (n, b.getNumSamples() - start);
    if (n <= 0)
        return 0.0f;
    double s = 0;
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
    {
        const double r = b.getRMSLevel (ch, start, n);
        s += r * r;
    }
    return (float) std::sqrt (s / b.getNumChannels());
}

// Convolucion por FFT, fuera de tiempo real
inline std::vector<float> convolve (const float* a, int na, const float* b, int nb)
{
    const int total = na + nb - 1;
    int order = 1;
    while ((1 << order) < total)
        ++order;
    const auto n = (size_t) 1 << order;

    juce::dsp::FFT fft (order);
    std::vector<float> fa (n * 2, 0.0f), fb (n * 2, 0.0f);
    std::copy (a, a + na, fa.begin());
    std::copy (b, b + nb, fb.begin());
    fft.performRealOnlyForwardTransform (fa.data(), true);
    fft.performRealOnlyForwardTransform (fb.data(), true);

    for (size_t i = 0; i <= n / 2; ++i)
    {
        const float re = fa[2 * i] * fb[2 * i] - fa[2 * i + 1] * fb[2 * i + 1];
        const float im = fa[2 * i] * fb[2 * i + 1] + fa[2 * i + 1] * fb[2 * i];
        fa[2 * i] = re;
        fa[2 * i + 1] = im;
    }
    fft.performRealOnlyInverseTransform (fa.data());
    fa.resize ((size_t) total);
    return fa;
}

// Cambia el tono sin cambiar la duracion: WSOLA + remuestreo. 'in' lleva 'pad' muestras de margen a cada lado.
inline Buffer pitchShift (const Buffer& in, double ratio, double sr)
{
    const int n = in.getNumSamples();
    if (std::abs (ratio - 1.0) < 1.0e-6)
        return in;

    const int win = juce::jmax (64, (int) (sr * 0.040)) & ~1;
    const int hop = win / 2;
    const int search = (int) (sr * 0.010);
    const int outN = (int) std::ceil (n * ratio) + win * 2;

    std::vector<float> mono ((size_t) n);
    for (int i = 0; i < n; ++i)
        mono[(size_t) i] = 0.5f * (in.getSample (0, i) + in.getSample (1, i));

    Buffer st (2, outN);
    st.clear();
    std::vector<float> w ((size_t) win);
    for (int i = 0; i < win; ++i)
        w[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) win);

    auto m = [&mono, n] (int i) { return i >= 0 && i < n ? mono[(size_t) i] : 0.0f; };

    int prev = 0;
    for (int k = 0; k * hop + win < outN; ++k)
    {
        const int ideal = (int) std::lround (k * hop / ratio) - hop;   // centro con centro
        int best = ideal;

        if (k > 0)
        {
            // Busca el trozo que mejor continua la onda anterior
            const int target = prev + hop;
            double bestScore = -1.0e30;
            auto score = [&] (int cand, int step)
            {
                double c = 0, e = 1.0e-9;
                for (int i = 0; i < hop; i += step)
                {
                    const double a = m (target + i), b = m (cand + i);
                    c += a * b;
                    e += b * b;
                }
                return c / std::sqrt (e);
            };
            for (int o = -search; o <= search; o += 4)
            {
                const double s = score (ideal + o, 4);
                if (s > bestScore) { bestScore = s; best = ideal + o; }
            }
            bestScore = -1.0e30;
            const int centre = best;
            for (int o = -4; o <= 4; ++o)
            {
                const double s = score (centre + o, 2);
                if (s > bestScore) { bestScore = s; best = centre + o; }
            }
        }

        for (int ch = 0; ch < 2; ++ch)
        {
            const auto* src = in.getReadPointer (ch);
            auto* dst = st.getWritePointer (ch) + k * hop;
            for (int i = 0; i < win; ++i)
            {
                const int p = best + i;
                if (p >= 0 && p < n)
                    dst[i] += src[p] * w[(size_t) i];
            }
        }
        prev = best;
    }

    // La salida del WSOLA va un salto por delante; se compensa al leer
    Buffer out (2, n);
    if (ratio > 1.0)
    {
        Biquad lp;
        lp.lowPass (sr, sr * 0.45 / ratio);
        filterBuffer (st, lp);
    }
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < n; ++i)
            out.setSample (ch, i, hermite (st.getReadPointer (ch), outN, i * ratio + hop));
    return out;
}
} // namespace jeyb
