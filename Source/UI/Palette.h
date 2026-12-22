#pragma once

#include <JuceHeader.h>

// Todos los colores del plugin. Solo morado y blanco.
namespace jeyb::Palette
{
    inline const juce::Colour canvas         { 0xFF120720 };
    inline const juce::Colour nightPurple    { 0xFF1A0B2E };
    inline const juce::Colour darkPurple     { 0xFF2D1457 };
    inline const juce::Colour mainPurple     { 0xFF7C3AED };
    inline const juce::Colour neonPurple     { 0xFFA855F7 };
    inline const juce::Colour lavenderTop    { 0xFFEDE4FF };
    inline const juce::Colour lavenderBottom { 0xFFD8C8FF };
    inline const juce::Colour white          { 0xFFFFFFFF };

    inline juce::Colour cardFill()   { return white.withAlpha (0.45f); }
    inline juce::Colour cardBorder() { return white.withAlpha (0.60f); }
    inline juce::Colour cardShadow() { return darkPurple.withAlpha (0.25f); }

    // Un tono de morado por efecto (THROW, REVERSE, STUTTER, TAPE, DEMON, DOUBLER, PHONE)
    inline juce::Colour fx (int index)
    {
        static const juce::uint32 tones[] = { 0xFF6D28D9, 0xFF8B5CF6, 0xFFC4B5FD, 0xFF9333EA,
                                              0xFF4C1D95, 0xFFA78BFA, 0xFFDDD6FE };
        return juce::Colour (tones[juce::jlimit (0, 6, index)]);
    }

    constexpr float cardCornerRadius = 14.0f;
    constexpr float disabledAlphaVal = 0.35f;
}

namespace jeyb
{
    inline juce::String utf8 (const char* text) { return juce::String::fromUTF8 (text); }
}
