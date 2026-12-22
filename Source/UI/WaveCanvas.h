#pragma once

#include "Controls.h"

namespace jeyb
{
// Regla, onda con zonas, carriles y minimapa
class WaveCanvas : public juce::Component
{
public:
    explicit WaveCanvas (Ctx);

    void refresh();     // 30 veces por segundo
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseMagnify (const juce::MouseEvent&, float) override;

    void deleteSelected();
    bool dropHighlight = false;

private:
    enum class Drag { none, create, move, left, right, erase, cursor, map, mapLeft, mapRight, shapePoint, pending };

    juce::Rectangle<float> rulerArea() const, waveArea() const, laneArea() const, mapArea() const;
    float xOf (double sample) const;
    double sampleAt (float x) const;
    juce::Rectangle<float> zoneRect (const Zone&) const;
    const Zone* zoneAt (juce::Point<float>, int preferFx = -1) const;
    juce::int64 snapped (double sample) const;
    float peak (double from, double to) const;
    void zoom (float x, double factor);
    void clampView();
    int shapePointAt (const Zone&, juce::Point<float>) const;
    juce::Point<float> shapePos (const Zone&, const ShapePoint&) const;
    void zoneMenu (int id);
    void fitTape (Zone&) const;
    void select (int id);

    void paintEmpty (juce::Graphics&);
    void paintListening (juce::Graphics&);
    void paintZone (juce::Graphics&, const Zone&, bool selected);
    void paintBars (juce::Graphics&);
    void paintRuler (juce::Graphics&);
    void paintMap (juce::Graphics&);
    void paintConfirm (juce::Graphics&);
    juce::Rectangle<float> confirmButton (int) const;

    Ctx ctx;
    Drag drag = Drag::none;
    int dragId = 0, dragPoint = -1;
    double dragOffset = 0, dragStartSample = 0;
    Zone original;
    bool editStarted = false;
    juce::Point<float> hover { -1, -1 };
    int lastRevision = -1;
    double lastHead = -2;
    bool lastBusy = false;
};
} // namespace jeyb
