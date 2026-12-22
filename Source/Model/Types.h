#pragma once

#include <JuceHeader.h>
#include <array>
#include <vector>

namespace jeyb
{
enum FxType { fxThrow = 0, fxReverse, fxStutter, fxTape, fxDemon, fxDoubler, fxPhone, numFx };

// Ajustes de una zona. El MIX y el ON son de todo el efecto (automatizables desde el DAW).
struct FxSettings
{
    int   mode  = 0;
    float dial  = 0.0f;   // si el dial es de tiempos, indice en FxInfo::lengths
    float k1    = 0.0f;
    float k2    = 0.0f;
    float level = 0.0f;   // dB
    float x1 = 0.0f, x2 = 0.0f, x3 = 0.0f; // pestana MORE

    bool operator== (const FxSettings& o) const
    {
        using juce::exactlyEqual;
        return mode == o.mode && exactlyEqual (dial, o.dial) && exactlyEqual (k1, o.k1) && exactlyEqual (k2, o.k2)
            && exactlyEqual (level, o.level) && exactlyEqual (x1, o.x1) && exactlyEqual (x2, o.x2) && exactlyEqual (x3, o.x3);
    }
    bool operator!= (const FxSettings& o) const { return ! (*this == o); }
};

struct ParamInfo
{
    const char* name;
    float min, max, def;
    enum Kind { percent, decibels, hertz, kiloHertz, seconds, semitones, number, repeats, none } kind;
    float skewMid; // valor en el centro del recorrido (0 = lineal)
};

struct LengthOption { const char* name; double beats; /* negras; negativo = compases */ };

struct FxInfo
{
    const char* name;
    const char* id;
    std::vector<const char*> modes;
    const char* dialName;
    std::vector<LengthOption> lengths;   // vacio = dial continuo
    ParamInfo dial;
    ParamInfo k1, k2;                    // k2.kind == none -> el segundo mando es MIX
    std::vector<ParamInfo> extras;       // pestana MORE
    float defaultMix;
    FxSettings defaults;
};

const FxInfo& fxInfo (int fx);

struct Preset { const char* name; FxSettings s; };
const std::vector<Preset>& fxPresets (int fx);

juce::String formatParam (const ParamInfo&, float value);

// Duracion en negras del tiempo elegido en el dial (0 si el dial no es de tiempos)
double dialBeats (int fx, const FxSettings&, double beatsPerBar);

struct ShapePoint { float x, y; };

struct Zone
{
    int id = 0;
    int fx = 0;
    juce::int64 start = 0, end = 0;     // muestras dentro de la captura
    FxSettings s;
    std::vector<ShapePoint> shape { { 0.0f, 1.0f }, { 1.0f, 1.0f } };
    bool random = false;

    juce::int64 length() const { return end - start; }
    float shapeAt (double t) const;     // t = 0..1
    bool  flatShape() const;
};

// Situacion de la captura en el proyecto del DAW
struct Timeline
{
    double sampleRate = 44100.0;
    double bpm = 120.0;
    int    tsNum = 4, tsDen = 4;
    double startPpq = 0.0;
    double startSeconds = 0.0;          // posicion del DAW al empezar la captura
    bool   bpmManual = false;

    double beatsPerBar() const          { return tsNum * 4.0 / tsDen; }
    double samplesPerBeat() const       { return sampleRate * 60.0 / bpm; }
    double toPpq (double sample) const  { return startPpq + sample / samplesPerBeat(); }
    double toSample (double ppq) const  { return (ppq - startPpq) * samplesPerBeat(); }
};

struct Document
{
    std::vector<Zone> zones;
    std::array<FxSettings, numFx> defaults;
    int nextId = 1;

    Document();
    Zone* find (int id);
    const Zone* find (int id) const;
    int count (int fx) const;

    int  add (Zone z);                  // devuelve el id
    void remove (int id);
    void resolveOverlaps (int id);      // la zona 'id' recorta a las del mismo efecto
};

std::unique_ptr<juce::XmlElement> toXml (const Document&);
void fromXml (const juce::XmlElement&, Document&);
} // namespace jeyb
