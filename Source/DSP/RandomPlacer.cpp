#include "RandomPlacer.h"
#include "RenderEngine.h"
#include <algorithm>

namespace jeyb
{
std::vector<Word> detectWords (const Buffer& dry, double sr)
{
    std::vector<Word> words;
    const int hop = juce::jmax (1, (int) (sr * 0.010));
    const int frames = dry.getNumSamples() / hop;
    if (frames < 4)
        return words;

    std::vector<float> e ((size_t) frames);
    float peak = 0;
    for (int i = 0; i < frames; ++i)
    {
        e[(size_t) i] = bufferRms (dry, i * hop, hop);
        peak = juce::jmax (peak, e[(size_t) i]);
    }
    std::vector<float> s (e);   // suavizado
    for (int i = 2; i < frames - 2; ++i)
        s[(size_t) i] = (e[(size_t) i - 2] + e[(size_t) i - 1] + e[(size_t) i] + e[(size_t) i + 1] + e[(size_t) i + 2]) / 5.0f;

    const float gate = juce::jmax (0.0056f, peak * 0.08f);
    int start = -1, quiet = 0;
    float valley = 0;

    auto close = [&] (int end)
    {
        if (start >= 0 && end - start >= 8)
            words.push_back ({ (juce::int64) start * hop, (juce::int64) end * hop, false, false });
        start = -1;
    };

    for (int i = 0; i < frames; ++i)
    {
        const float v = s[(size_t) i];
        if (start < 0)
        {
            if (v > gate) { start = i; valley = v; quiet = 0; }
            continue;
        }
        if (v < gate)
        {
            if (++quiet >= 6) { close (i - quiet + 1); continue; }
        }
        else quiet = 0;

        if (i - start < 14) { valley = v; continue; }
        valley = juce::jmin (valley, v);
        if (v > valley * 2.0f && v > gate * 1.5f)     // ataque nuevo dentro de la frase
        {
            const int cut = juce::jmax (start + 8, i - 3);
            close (cut);
            start = cut;
            valley = v;
        }
    }
    close (frames);

    const auto gap = (juce::int64) (sr * 0.28);
    for (size_t i = 0; i < words.size(); ++i)
    {
        words[i].phraseStart = i == 0 || words[i].start - words[i - 1].end > gap;
        words[i].phraseEnd = i + 1 == words.size() || words[i + 1].start - words[i].end > gap;
    }
    return words;
}

int placeRandom (Document& doc, const std::vector<Word>& words, const Timeline& tl, juce::int64 total,
                 const RandomOptions& opt, juce::Random& rng)
{
    doc.zones.erase (std::remove_if (doc.zones.begin(), doc.zones.end(), [] (const Zone& z) { return z.random; }), doc.zones.end());
    if (words.empty())
        return 0;

    const double block = 4.0 * tl.beatsPerBar() * tl.samplesPerBeat();
    const int perBlock[] = { 1, 2, 4 };
    int placed = 0;

    for (double b = 0; b < (double) total; b += block)
    {
        std::vector<Word> here;
        for (auto& w : words)
            if ((double) w.start >= b && (double) w.start < b + block)
                here.push_back (w);

        const int wanted = juce::jmax (1, perBlock[juce::jlimit (0, 2, opt.amount)] - (opt.amount > 0 && rng.nextFloat() < 0.4f ? 1 : 0));
        for (int k = 0; k < wanted && ! here.empty(); ++k)
        {
            const int wi = rng.nextInt ((int) here.size());
            const Word w = here[(size_t) wi];
            here.erase (here.begin() + wi);

            //              THROW REVERSE STUTTER TAPE DEMON DOUBLER PHONE
            float weight[] = { 1.0f, 1.0f, 1.2f, 0.4f, 1.0f, 0.9f, 0.9f };
            if (w.phraseEnd)   { weight[fxThrow] = 4.0f; weight[fxTape] = 2.5f; }
            if (w.phraseStart) { weight[fxReverse] = 4.0f; weight[fxStutter] = 2.0f; }
            for (auto& o : doc.zones)       // cuanto mas usado, menos probable
                if (o.random)
                    weight[o.fx] *= 0.45f;
            float sum = 0;
            for (int i = 0; i < numFx; ++i)
            {
                if (! opt.allowed[(size_t) i])
                    weight[i] = 0;
                sum += weight[i];
            }
            if (sum <= 0)
                return placed;
            float pick = rng.nextFloat() * sum;
            int fx = 0;
            while (fx < numFx - 1 && (pick -= weight[fx]) > 0)
                ++fx;
            while (weight[fx] <= 0)
                fx = (fx + numFx - 1) % numFx;

            Zone z;
            z.fx = fx;
            z.random = true;
            z.s = doc.defaults[(size_t) fx];
            const auto& ps = fxPresets (fx);
            z.s = ps[(size_t) rng.nextInt ((int) ps.size())].s;

            // El principio se queda en el ataque real; el final se ajusta a la rejilla de 1/16
            const double grid = tl.samplesPerBeat() * 0.25;
            z.start = w.start;
            const double endPpq = tl.toPpq ((double) w.end);
            z.end = (juce::int64) tl.toSample (std::ceil (endPpq * 4.0 - 0.25) / 4.0);
            z.end = juce::jlimit (z.start + (juce::int64) grid, z.start + (juce::int64) (tl.samplesPerBeat() * tl.beatsPerBar()), z.end);
            z.end = juce::jmin (z.end, total);
            if (z.length() < (juce::int64) (grid * 0.5))
                continue;

            // Nunca mas de dos efectos a la vez ni encima de una zona del mismo efecto
            int overlaps = 0;
            bool sameFx = false;
            for (auto& o : doc.zones)
                if (o.start - leadSamples (o, tl) < z.end && o.end > z.start - leadSamples (z, tl))
                {
                    ++overlaps;
                    sameFx = sameFx || o.fx == fx;
                }
            if (overlaps >= 2 || sameFx)
                continue;

            doc.add (z);
            ++placed;
        }
    }
    return placed;
}
} // namespace jeyb
