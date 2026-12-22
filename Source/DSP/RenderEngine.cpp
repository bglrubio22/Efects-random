#include "RenderEngine.h"
#include <algorithm>
#include <random>

namespace jeyb
{
namespace
{
    struct Ctx
    {
        const Timeline& tl;
        double sr;
        float mix;
        std::vector<std::pair<juce::int64, juce::int64>>& wet;
    };

    float edge (juce::int64 i, juce::int64 n, double sr, double ms = 4.0)
    {
        const double f = juce::jmax (1.0, juce::jmin (sr * ms * 0.001, n * 0.5));
        const double g = juce::jmin ((i + 0.5) / f, (n - i - 0.5) / f);
        return g >= 1.0 ? 1.0f : (float) juce::jmax (0.0, 0.5 - 0.5 * std::cos (juce::MathConstants<double>::pi * g));
    }

    // Efectos que sustituyen (o cubren) la voz dentro de la zona
    void insert (Buffer& work, const Zone& z, const Ctx& c, const Buffer& y, bool additive)
    {
        const int n = juce::jmin (y.getNumSamples(), (int) (juce::jmin (z.end, (juce::int64) work.getNumSamples()) - z.start));
        const float g = dbToGain (z.s.level);
        for (int ch = 0; ch < 2; ++ch)
        {
            auto* w = work.getWritePointer (ch) + z.start;
            const auto* p = y.getReadPointer (ch);
            for (int i = 0; i < n; ++i)
            {
                const float a = c.mix * edge (i, n, c.sr) * z.shapeAt ((double) i / n);
                w[i] = additive ? w[i] + p[i] * g * a : w[i] + (p[i] * g - w[i]) * a;
            }
        }
        c.wet.push_back ({ z.start, z.start + n });
    }

    //==============================================================================
    void tape (Buffer& work, const Zone& z, const Ctx& c)
    {
        const int n = (int) z.length();
        const int L = juce::jlimit (1, n, (int) (dialBeats (fxTape, z.s, c.tl.beatsPerBar()) * c.tl.samplesPerBeat()));
        const int pad = 4;
        const auto src = slice (work, z.start - pad, n + pad * 2);
        Buffer y (2, n);
        y.clear();
        const double tone = z.s.k1 * 0.01;

        for (int ch = 0; ch < 2; ++ch)
        {
            const auto* s = src.getReadPointer (ch);
            auto* d = y.getWritePointer (ch);
            double pos = z.s.mode == 1 ? -1.0 : 0.0;
            double lp1 = 0, lp2 = 0;

            for (int i = 0; i < n; ++i)
            {
                double speed = 1.0;
                const double t = juce::jmin (1.0, (double) i / L);
                if (z.s.mode == 0)      { speed = 1.0 - t; speed = std::pow (speed, 1.15); }
                else if (z.s.mode == 1) { speed = t; }
                else                    { speed = 0.5; }

                double read = pos;
                if (z.s.mode == 1)      // acaba sincronizada con la voz original
                    read = i < L ? L * 0.5 + 0.5 * i * (double) i / L : (double) i;

                float v = hermite (s, src.getNumSamples(), read + pad);
                const double fc = juce::jmax (120.0, 18000.0 * std::pow (juce::jmax (0.0, speed), tone * 3.0));
                const double k = 1.0 - std::exp (-juce::MathConstants<double>::twoPi * juce::jmin (fc, c.sr * 0.45) / c.sr);
                if (tone > 0.001 && speed < 0.999)
                {
                    lp1 += k * (v - lp1);
                    lp2 += k * (lp1 - lp2);
                    v = (float) lp2;
                }
                else { lp1 = lp2 = v; }

                if (z.s.mode == 0)      // al pararse se apaga, sin dejar un valor fijo
                    v *= (float) juce::jmin (1.0, speed * 12.0);
                d[i] = v;
                pos += speed;
            }
        }
        insert (work, z, c, y, false);
    }

    void demon (Buffer& work, const Zone& z, const Ctx& c)
    {
        const int n = (int) z.length();
        const int pad = (int) (c.sr * 0.08);
        const auto src = slice (work, z.start - pad, n + pad * 2);
        auto sh = pitchShift (src, std::pow (2.0, z.s.dial / 12.0), c.sr);
        Buffer y = slice (sh, pad, n);

        const float g = z.s.k1 * 0.1f;
        if (g > 0.001f)
        {
            const float before = bufferRms (y, 0, n);
            const float drive = 1.0f + g * 9.0f;
            for (int ch = 0; ch < 2; ++ch)
            {
                auto* d = y.getWritePointer (ch);
                double ph = 0;
                for (int i = 0; i < n; ++i)
                {
                    const double f = 46.0 + 14.0 * std::sin (i / c.sr * 5.3);
                    ph += juce::MathConstants<double>::twoPi * f / c.sr;
                    const float am = 1.0f - g * 0.55f * (0.5f + 0.5f * (float) std::sin (ph));
                    const float bias = 0.18f * g;
                    d[i] = (std::tanh (d[i] * drive + bias) - std::tanh (bias)) * am;
                }
            }
            Biquad dc;
            dc.highPass (c.sr, 30);
            filterBuffer (y, dc);
            y.applyGain (juce::jlimit (0.05f, 4.0f, before / juce::jmax (1.0e-6f, bufferRms (y, 0, n))));
        }

        Biquad lp;
        lp.lowPass (c.sr, 16000.0 * std::pow (1500.0 / 16000.0, z.s.k2 * 0.01));
        filterBuffer (y, lp);
        insert (work, z, c, y, z.s.mode == 1);
    }

    void doubler (Buffer& work, const Zone& z, const Ctx& c)
    {
        const int n = (int) z.length();
        const int pad = (int) (c.sr * 0.08);
        const auto src = slice (work, z.start - pad, n + pad * 2);
        const double cents = 9.0 * z.s.dial * 0.01;

        struct Voice { double cents, ms; float pan, lfo; };
        std::vector<Voice> voices;
        if (z.s.mode == 0)      voices = { { cents, 9, -1, 0 }, { -cents, 13, 1, 0 } };
        else if (z.s.mode == 1) voices = { { cents, 18, -1, 0 }, { -cents, 27, 1, 0 } };
        else                    voices = { { cents, 12, -1, 0.4f }, { -cents, 17, 1, 0.53f }, { cents * 0.5, 24, 0.5f, 0.31f }, { -cents * 0.5, 30, -0.5f, 0.47f } };

        Buffer y (2, n);
        y.clear();
        const float vg = z.s.mode == 2 ? 0.75f : 1.0f;

        for (auto& v : voices)
        {
            const auto sh = pitchShift (src, std::pow (2.0, v.cents / 1200.0), c.sr);
            const float gl = std::sqrt (0.5f * (1.0f - v.pan)), gr = std::sqrt (0.5f * (1.0f + v.pan));
            for (int i = 0; i < n; ++i)
            {
                double delay = v.ms;
                if (v.lfo > 0)
                    delay += 1.6 * (z.s.dial * 0.01) * std::sin (juce::MathConstants<double>::twoPi * v.lfo * i / c.sr + v.ms);
                const double p = pad + i - juce::jmax (1.0, delay) * 0.001 * c.sr;
                const float m = 0.5f * (hermite (sh.getReadPointer (0), sh.getNumSamples(), p) + hermite (sh.getReadPointer (1), sh.getNumSamples(), p));
                y.addSample (0, i, m * gl * vg);
                y.addSample (1, i, m * gr * vg);
            }
        }

        if (z.s.k1 > 5.0f)      // los graves se quedan en el centro
        {
            Biquad hp;
            hp.highPass (c.sr, z.s.k1);
            filterBuffer (y, hp);
        }
        insert (work, z, c, y, true);
    }

    void phone (Buffer& work, const Zone& z, const Ctx& c)
    {
        const int n = (int) z.length();
        auto y = slice (work, z.start, n);
        for (int i = 0; i < n; ++i)     // telefono = mono
        {
            const float m = 0.5f * (y.getSample (0, i) + y.getSample (1, i));
            y.setSample (0, i, m);
            y.setSample (1, i, m);
        }
        const float before = bufferRms (y, 0, n);

        const double lo[] = { 300, 500, 700 }, hi[] = { 3400, 5000, 3000 };
        const double amount = z.s.dial * 0.01;
        // 60 % = banda clasica; mas = mas estrecha; menos = mas abierta
        const double squeeze = std::pow (2.2, (amount - 0.6) / 0.6);
        const double f1 = lo[z.s.mode] * squeeze;
        const double f2 = juce::jmax (f1 * 1.6, hi[z.s.mode] / squeeze);

        Biquad h1, h2, l1, l2;
        h1.highPass (c.sr, f1, 0.541); h2.highPass (c.sr, f1, 1.307);
        l1.lowPass (c.sr, f2, 0.541);  l2.lowPass (c.sr, f2, 1.307);
        auto band = [&] { filterBuffer (y, h1); filterBuffer (y, h2); filterBuffer (y, l1); filterBuffer (y, l2); };
        band();

        if (z.s.mode == 2)
        {
            Biquad pk;
            pk.peak (c.sr, 1500, 1.4, 9);
            filterBuffer (y, pk);
        }

        const float r = juce::jmax (1.0e-5f, bufferRms (y, 0, n));
        const float drive = z.s.k1 * 0.01f * (z.s.mode == 1 ? 1.5f : z.s.mode == 2 ? 1.8f : 1.0f);
        if (drive > 0.001f && before > 1.0e-5f)
        {
            const float in = (0.25f + drive * 2.2f) / (r * 2.0f);
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < n; ++i)
                    y.setSample (ch, i, std::tanh (y.getSample (ch, i) * in));
            band();
        }

        if (z.s.mode == 2)
        {
            const int d = (int) (c.sr * 0.055);
            for (int ch = 0; ch < 2; ++ch)
                for (int i = d; i < n; ++i)
                    y.addSample (ch, i, y.getSample (ch, i - d) * 0.28f);
        }

        const float after = bufferRms (y, 0, n);
        if (after > 1.0e-6f)
            y.applyGain (juce::jmin (before / after, 40.0f));

        if (z.s.k2 > 0.1f)
        {
            Buffer nb (2, n);
            std::minstd_rand rng ((unsigned) z.id * 97u + 5u);
            std::uniform_real_distribution<float> u (-1.0f, 1.0f);
            for (int i = 0; i < n; ++i)
            {
                const float v = u (rng);
                nb.setSample (0, i, v);
                nb.setSample (1, i, v);
            }
            filterBuffer (nb, h1);
            filterBuffer (nb, l1);
            const float nr = juce::jmax (1.0e-6f, bufferRms (nb, 0, n));
            const float g = juce::jmax (before, 0.003f) * z.s.k2 * 0.01f * 0.5f / nr;
            for (int ch = 0; ch < 2; ++ch)
                y.addFrom (ch, 0, nb, ch, 0, n, g);
        }
        insert (work, z, c, y, false);
    }

    //==============================================================================
    void stutter (Buffer& work, const Zone& z, const Ctx& c)
    {
        const auto slices = stutterSlices (z, c.tl);
        if (slices.empty())
            return;
        int longest = 1;
        for (auto& s : slices)
            longest = juce::jmax (longest, s.second);
        // Solo la palabra dibujada: si la repeticion es mas larga, el resto queda en silencio
    auto src = slice (work, z.start, longest);
    const int word = (int) juce::jmin (z.length(), (juce::int64) longest);
    if (word < longest)
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            for (int i = 0; i < word; ++i)
                src.setSample (ch, i, src.getSample (ch, i) * edge (i, word, c.sr));
            src.clear (ch, word, longest - word);
        }
    }
        const float level = dbToGain (z.s.level);
        const auto first = slices.front().first;
        const double span = juce::jmax (1.0, (double) (z.start - first));

        for (auto& s : slices)
        {
            const double t = (double) (s.first - first) / span;
            const double last = juce::jmax (1.0e-9, (double) (slices.back().first - first) / span);
            const float rise = dbToGain ((float) (-z.s.k2 * (1.0 - (slices.size() > 1 ? t / last : 1.0))));
            const float g = level * rise;
            const auto begin = juce::jmax ((juce::int64) 0, -s.first);
            for (int ch = 0; ch < 2; ++ch)
            {
                auto* w = work.getWritePointer (ch);
                const auto* p = src.getReadPointer (ch);
                for (int i = (int) begin; i < s.second; ++i)
                {
                    const float a = c.mix * z.shapeAt (((double) (s.first + i - first)) / span);
                    auto& o = w[s.first + i];
                    o += (p[i] * g * edge (i, s.second, c.sr, 3.0) - o) * a;
                }
            }
        }
        c.wet.push_back ({ juce::jmax ((juce::int64) 0, first), z.start });
    }

    void reverse (Buffer& work, const Zone& z, const Ctx& c)
    {
        const int L = (int) leadSamples (z, c.tl);
        const int n = (int) juce::jmin (z.length(), (juce::int64) (c.sr * 4.0));
        if (L < 64 || n < 64)
            return;
        const auto word = slice (work, z.start, n);
        const float ref = bufferRms (word, 0, n);
        if (ref < 1.0e-6f)
            return;

        // Respuesta sintetica: ruido con caida exponencial (-60 dB en SIZE segundos)
        const double size = juce::jmax (0.1, (double) z.s.k1);
        const int m = juce::jlimit (256, L + n, (int) (size * c.sr * 1.1));
        std::vector<float> out (0);
        Buffer swell (2, L);

        for (int ch = 0; ch < 2; ++ch)
        {
            std::minstd_rand rng (1234u + (unsigned) ch * 777u);
            std::normal_distribution<float> nd (0.0f, 1.0f);
            std::vector<float> ir ((size_t) m);
            const double cut = z.s.mode == 0 ? 9000 : z.s.mode == 1 ? 16000 : 3200;
            double lp = 0;
            for (int i = 0; i < m; ++i)
            {
                const double t = i / c.sr;
                const double f = cut * (0.35 + 0.65 * std::exp (-t * 2.0 / size));   // la cola se oscurece
                const double k = 1.0 - std::exp (-juce::MathConstants<double>::twoPi * juce::jmin (f, c.sr * 0.45) / c.sr);
                lp += k * (nd (rng) - lp);
                ir[(size_t) i] = (float) (lp * std::exp (-6.9078 * t / size) * juce::jmin (1.0, t / 0.004));
            }

            std::vector<float> rev ((size_t) n);
            for (int i = 0; i < n; ++i)
                rev[(size_t) i] = word.getSample (ch, n - 1 - i) * edge (i, n, c.sr);

            out = convolve (rev.data(), n, ir.data(), m);

            // Al darle la vuelta, la muestra n del resultado cae justo antes del ataque
            for (int i = 0; i < L; ++i)
            {
                const int k = n + (L - 1 - i);
                swell.setSample (ch, i, k < (int) out.size() ? out[(size_t) k] : 0.0f);
            }
        }

        Biquad hp, lp;
        hp.highPass (c.sr, 140);
        lp.lowPass (c.sr, z.s.k2);
        filterBuffer (swell, hp);
        if (z.s.k2 < 15900.0f)
            filterBuffer (swell, lp);

        const int tail = juce::jmin (L, (int) (c.sr * 0.15));
        const float r = juce::jmax (1.0e-9f, bufferRms (swell, L - tail, tail));
        const float g = ref * 1.1f / r * dbToGain (z.s.level) * c.mix;

        for (int i = 0; i < L; ++i)
        {
            const auto p = z.start - L + i;
            if (p < 0)
                continue;
            const double t = (double) i / L;
            const float fadeIn = (float) std::pow (t, 1.4);
            const float fadeOut = juce::jmin (1.0f, (float) (L - i) / (float) (c.sr * 0.006));
            const float a = g * fadeIn * fadeOut * z.shapeAt (t);
            for (int ch = 0; ch < 2; ++ch)
                work.addSample (ch, (int) p, swell.getSample (ch, i) * a);
        }
    }

    void throwEcho (Buffer& work, const Zone& z, const Ctx& c, const Buffer& dry)
    {
        const int n = (int) z.length();
        const int D = (int) (dialBeats (fxThrow, z.s, c.tl.beatsPerBar()) * c.tl.samplesPerBeat());
        const float fb = z.s.k1 * 0.01f;
        const float spread = z.s.k2 * 0.01f;

        Buffer rep = slice (work, z.start, n);
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < n; ++i)
                rep.setSample (ch, i, rep.getSample (ch, i) * edge (i, n, c.sr) * z.shapeAt ((double) i / n));

        Biquad lc, hc;
        lc.highPass (c.sr, z.s.x1);
        hc.lowPass (c.sr, z.s.x2);
        filterBuffer (rep, lc);
        filterBuffer (rep, hc);

        Biquad age;         // desgaste de cada repeticion
        age.lowPass (c.sr, z.s.mode == 0 ? 6500 : 3800, 0.6);

        std::vector<float> duck;
        if (z.s.x3 > 0.5f)
        {
            duck.resize ((size_t) work.getNumSamples());
            float env = 0;
            const float att = 1.0f - std::exp (-1.0f / (float) (c.sr * 0.01)), rel = 1.0f - std::exp (-1.0f / (float) (c.sr * 0.18));
            for (int i = 0; i < work.getNumSamples(); ++i)
            {
                const float x = i < dry.getNumSamples() ? std::abs (dry.getSample (0, i)) : 0.0f;
                env += (x > env ? att : rel) * (x - env);
                duck[(size_t) i] = 1.0f - z.s.x3 * 0.01f * juce::jmin (1.0f, env * 8.0f);
            }
        }

        float g = 0.8f * dbToGain (z.s.level) * c.mix;
        for (int k = 1; k <= 200 && g > 0.0009f; ++k)
        {
            const auto at = z.start + (juce::int64) k * D;
            if (at >= work.getNumSamples())
                break;

            if (z.s.mode != 2)
            {
                filterBuffer (rep, age);
                if (z.s.mode == 0)
                {
                    Buffer tmp (2, n);
                    for (int ch = 0; ch < 2; ++ch)
                        for (int i = 0; i < n; ++i)
                        {
                            const double wob = c.sr * 0.00035 * (1.0 + std::sin (juce::MathConstants<double>::twoPi * 0.9 * i / c.sr + k));
                            tmp.setSample (ch, i, std::tanh (1.4f * hermite (rep.getReadPointer (ch), n, i - wob)) / 1.4f);
                        }
                    rep = tmp;
                }
            }

            const float side = (k & 1) != 0 ? -1.0f : 1.0f;
            const float pan[] = { juce::jmin (1.0f, 1.0f - side * spread), juce::jmin (1.0f, 1.0f + side * spread) };
            const int len = (int) juce::jmin ((juce::int64) n, work.getNumSamples() - at);
            for (int ch = 0; ch < 2; ++ch)
            {
                auto* w = work.getWritePointer (ch) + at;
                const auto* p = rep.getReadPointer (ch);
                const auto* q = rep.getReadPointer (1 - ch);
                for (int i = 0; i < len; ++i)
                {
                    // al abrirse, cada lado recibe la suma para no perder informacion
                    const float v = p[i] * (1.0f - 0.5f * spread) + q[i] * 0.5f * spread;
                    w[i] += v * g * pan[ch] * (duck.empty() ? 1.0f : duck[(size_t) (at + i)]);
                }
            }
            g *= fb;
        }
    }
}

//==============================================================================
bool Rendered::isWetAt (juce::int64 pos) const
{
    auto it = std::upper_bound (wetRanges.begin(), wetRanges.end(), pos,
                                [] (juce::int64 p, const auto& r) { return p < r.first; });
    return it != wetRanges.begin() && pos < std::prev (it)->second;
}

juce::int64 leadSamples (const Zone& z, const Timeline& tl)
{
    if (z.fx != fxReverse && z.fx != fxStutter)
        return 0;
    return (juce::int64) (dialBeats (z.fx, z.s, tl.beatsPerBar()) * tl.samplesPerBeat());
}

std::vector<std::pair<juce::int64, int>> stutterSlices (const Zone& z, const Timeline& tl)
{
    std::vector<std::pair<juce::int64, int>> out;
    const double beat = tl.samplesPerBeat();
    const double total = dialBeats (fxStutter, z.s, tl.beatsPerBar());
    const int maxReps = z.s.k1 > 16.5f ? 100000 : juce::roundToInt (z.s.k1);
    const double rates[] = { 1.0, 0.5, 0.25, 0.125 };

    std::vector<double> lens;           // en negras, de la primera a la ultima
    if (z.s.mode < 4)
    {
        const double r = rates[z.s.mode];
        lens.assign ((size_t) juce::jmax (1, (int) std::floor (total / r + 1.0e-6)), r);
    }
    else                                // BUILD: cada vez mas rapido
    {
        const double part = total / 4.0;
        for (double r : rates)
        {
            const double use = juce::jmin (r, part);
            for (int i = 0; i < (int) std::floor (part / use + 1.0e-6); ++i)
                lens.push_back (use);
        }
    }
    if ((int) lens.size() > maxReps)
        lens.erase (lens.begin(), lens.end() - maxReps);

    double back = 0;
    for (double l : lens)
        back += l;
    for (double l : lens)
    {
        const auto a = z.start - (juce::int64) std::llround (back * beat);
        back -= l;
        const auto b = z.start - (juce::int64) std::llround (juce::jmax (0.0, back) * beat);
        if (b > 0 && b > a)
            out.push_back ({ a, (int) (b - a) });
    }
    return out;
}

std::shared_ptr<Rendered> renderDocument (std::shared_ptr<const Buffer> dry, const Document& doc, const Timeline& tl,
                                          const RenderSettings& rs, const std::function<bool()>& shouldStop)
{
    auto r = std::make_shared<Rendered>();
    r->dry = dry;
    r->sampleRate = tl.sampleRate;
    const int n = dry->getNumSamples();

    // Espacio para la cola del THROW despues del final
    juce::int64 total = n;
    for (auto& z : doc.zones)
    {
        if (z.fx == fxThrow && rs.on[fxThrow])
        {
            const double d = dialBeats (fxThrow, z.s, tl.beatsPerBar()) * tl.samplesPerBeat();
            const double reps = juce::jlimit (1.0, 200.0, std::log (0.001) / std::log (juce::jlimit (0.001, 0.95, z.s.k1 * 0.01)) + 1.0);
            total = juce::jmax (total, juce::jmin (z.end + (juce::int64) (d * reps), (juce::int64) (n + tl.sampleRate * 10.0)));
        }
    }

    r->full.setSize (2, (int) total, false, false, false);
    for (int ch = 0; ch < 2; ++ch)
    {
        r->full.copyFrom (ch, 0, *dry, juce::jmin (ch, dry->getNumChannels() - 1), 0, n);
        if (total > n)
            r->full.clear (ch, n, (int) total - n);
    }

    bool any = false;
    for (int fx : { (int) fxTape, (int) fxDemon, (int) fxStutter, (int) fxDoubler, (int) fxPhone, (int) fxReverse, (int) fxThrow })
    {
        if (! rs.on[(size_t) fx] || rs.mix[(size_t) fx] <= 0.0001f)
            continue;

        for (auto z : doc.zones)
        {
            if (z.fx != fx)
                continue;
            if (shouldStop())
                return nullptr;
            z.start = juce::jlimit ((juce::int64) 0, (juce::int64) n, z.start);
            z.end = juce::jlimit (z.start, (juce::int64) n, z.end);
            if (z.length() < 64)
                continue;

            any = true;
            Ctx c { tl, tl.sampleRate, rs.mix[(size_t) fx], r->wetRanges };
            switch (fx)
            {
                case fxTape:    tape (r->full, z, c); break;
                case fxDemon:   demon (r->full, z, c); break;
                case fxStutter: stutter (r->full, z, c); break;
                case fxDoubler: doubler (r->full, z, c); break;
                case fxPhone:   phone (r->full, z, c); break;
                case fxReverse: reverse (r->full, z, c); break;
                case fxThrow:   throwEcho (r->full, z, c, *dry); break;
                default: break;
            }
        }
    }

    r->hasFx = any;
    if (any)    // limitador suave, solo donde los efectos se pasan de nivel
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            auto* d = r->full.getWritePointer (ch);
            for (int i = 0; i < (int) total; ++i)
            {
                const float a = std::abs (d[i]);
                if (a > 0.85f && ! juce::exactlyEqual (d[i], r->drySample (juce::jmin (ch, dry->getNumChannels() - 1), i)))
                    d[i] = std::copysign (0.85f + 0.116f * std::tanh ((a - 0.85f) / 0.116f), d[i]);
            }
        }
    }

    auto& w = r->wetRanges;
    std::sort (w.begin(), w.end());
    std::vector<std::pair<juce::int64, juce::int64>> merged;
    for (auto& p : w)
    {
        if (! merged.empty() && p.first <= merged.back().second)
            merged.back().second = juce::jmax (merged.back().second, p.second);
        else
            merged.push_back (p);
    }
    w.swap (merged);

    const int pb = Rendered::peakBlock;
    r->peaks.resize ((size_t) ((total + pb - 1) / pb));
    for (size_t i = 0; i < r->peaks.size(); ++i)
    {
        const int s = (int) i * pb, len = juce::jmin (pb, (int) total - s);
        r->peaks[i] = juce::jmax (r->full.getMagnitude (0, s, len), r->full.getMagnitude (1, s, len));
    }
    return r;
}
} // namespace jeyb
