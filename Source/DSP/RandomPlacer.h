#pragma once

#include "../Model/Types.h"
#include "DspUtils.h"

namespace jeyb
{
struct Word { juce::int64 start, end; bool phraseStart, phraseEnd; };

// Localiza las palabras (tramos con voz separados por ataques o silencios)
std::vector<Word> detectWords (const Buffer& dry, double sampleRate);

struct RandomOptions
{
    int amount = 1;                                   // 0 poco, 1 medio, 2 mucho
    std::array<bool, numFx> allowed { true, true, true, true, true, true, true };
};

// Quita las zonas que creo RANDOM antes y coloca otras nuevas. Respeta las hechas a mano.
int placeRandom (Document&, const std::vector<Word>&, const Timeline&, juce::int64 totalSamples,
                 const RandomOptions&, juce::Random&);
} // namespace jeyb
