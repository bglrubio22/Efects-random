#pragma once

#include "../Model/Types.h"
#include "DspUtils.h"
#include <functional>
#include <memory>

namespace jeyb
{
// Resultado de un render. No se modifica despues de publicarlo.
struct Rendered
{
    std::shared_ptr<const Buffer> dry;
    Buffer full;                                                  // voz + efectos + cola final
    std::vector<std::pair<juce::int64, juce::int64>> wetRanges;   // donde el efecto sustituye a la voz
    std::vector<float> peaks;                                     // un pico cada peakBlock muestras
    double sampleRate = 44100.0;
    bool hasFx = false;

    static constexpr int peakBlock = 256;

    bool isWetAt (juce::int64 pos) const;
    float drySample (int ch, juce::int64 pos) const
    {
        return dry != nullptr && pos >= 0 && pos < dry->getNumSamples() ? dry->getSample (ch, (int) pos) : 0.0f;
    }
    float wetSample (int ch, juce::int64 pos) const
    {
        const float f = full.getSample (ch, (int) pos);
        return isWetAt (pos) ? f : f - drySample (ch, pos);
    }
};

struct RenderSettings
{
    std::array<bool, numFx>  on;
    std::array<float, numFx> mix;   // 0..1
};

// Tramo que ocupa la preparacion (REVERSE y STUTTER) antes de la zona, en muestras
juce::int64 leadSamples (const Zone&, const Timeline&);

// Devuelve nullptr si shouldStop() pide cancelar
std::shared_ptr<Rendered> renderDocument (std::shared_ptr<const Buffer> dry, const Document&, const Timeline&,
                                          const RenderSettings&, const std::function<bool()>& shouldStop);

// Posiciones y duraciones de las repeticiones del STUTTER (muestras absolutas)
std::vector<std::pair<juce::int64, int>> stutterSlices (const Zone&, const Timeline&);
} // namespace jeyb
