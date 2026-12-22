#include "Types.h"
#include <algorithm>
#include <cmath>

namespace jeyb
{
namespace
{
    using P = ParamInfo;

    const std::vector<LengthOption> syncOpts { { "1/16", 0.25 }, { "1/8T", 1.0 / 3.0 }, { "1/8", 0.5 }, { "1/8D", 0.75 },
                                               { "1/4", 1.0 }, { "1/4D", 1.5 }, { "1/2", 2.0 }, { "1 BAR", -1.0 } };
    const std::vector<LengthOption> revOpts  { { "1/16", 0.25 }, { "1/8", 0.5 }, { "1/4", 1.0 }, { "1/2", 2.0 }, { "1 BAR", -1.0 }, { "2 BARS", -2.0 } };
    const std::vector<LengthOption> stOpts   { { "1/4", 1.0 }, { "1/2", 2.0 }, { "1 BAR", -1.0 }, { "2 BARS", -2.0 } };
    const std::vector<LengthOption> tapeOpts { { "1/8", 0.5 }, { "1/4", 1.0 }, { "1/2", 2.0 }, { "1 BAR", -1.0 }, { "2 BARS", -2.0 } };

    const P noParam { "", 0, 1, 0, P::none, 0 };

    FxSettings mk (int mode, float dial, float k1, float k2, float level = 0, float x1 = 0, float x2 = 0, float x3 = 0)
    {
        FxSettings s;
        s.mode = mode; s.dial = dial; s.k1 = k1; s.k2 = k2; s.level = level; s.x1 = x1; s.x2 = x2; s.x3 = x3;
        return s;
    }

    std::vector<FxInfo> makeInfos()
    {
        std::vector<FxInfo> v;
        v.push_back ({ "THROW", "throw", { "TAPE", "ANALOG", "DIGITAL" }, "SYNC", syncOpts, noParam,
                       { "FEEDBACK", 0, 95, 45, P::percent, 0 }, { "SPREAD", 0, 100, 100, P::percent, 0 },
                       { { "LOW CUT", 20, 1000, 180, P::hertz, 200 }, { "HIGH CUT", 1000, 18000, 9000, P::kiloHertz, 6000 }, { "DUCK", 0, 100, 0, P::percent, 0 } },
                       100, mk (0, 4, 45, 100, 0, 180, 9000, 0) });
        v.push_back ({ "REVERSE", "reverse", { "SMOOTH", "BRIGHT", "DARK" }, "LENGTH", revOpts, noParam,
                       { "SIZE", 0.3f, 8, 3, P::seconds, 2.5f }, { "TONE", 1000, 16000, 16000, P::kiloHertz, 6000 }, {},
                       80, mk (0, 3, 3, 16000) });
        v.push_back ({ "STUTTER", "stutter", { "1/4", "1/8", "1/16", "1/32", "BUILD" }, "LENGTH", stOpts, noParam,
                       { "REPEATS", 1, 17, 17, P::repeats, 0 }, { "RISE", 0, 24, 12, P::decibels, 0 }, {},
                       100, mk (1, 1, 17, 12) });
        v.push_back ({ "TAPE", "tape", { "STOP", "START", "HALF" }, "LENGTH", tapeOpts, noParam,
                       { "TONE", 0, 100, 40, P::percent, 0 }, noParam, {},
                       100, mk (0, 2, 40, 0) });
        v.push_back ({ "DEMON", "demon", { "FULL", "LAYER" }, "PITCH", {}, { "PITCH", -24, 12, -12, P::semitones, 0 },
                       { "GROWL", 0, 10, 0, P::number, 0 }, { "DARK", 0, 100, 30, P::percent, 0 }, {},
                       100, mk (1, -12, 0, 30) });
        v.push_back ({ "DOUBLER", "doubler", { "TIGHT", "WIDE", "CHORUS" }, "DETUNE", {}, { "DETUNE", 0, 300, 100, P::percent, 0 },
                       { "MONO BELOW", 0, 500, 150, P::hertz, 0 }, noParam, {},
                       50, mk (0, 100, 150, 0) });
        v.push_back ({ "PHONE", "phone", { "PHONE", "RADIO", "MEGA" }, "BAND", {}, { "BAND", 0, 100, 60, P::percent, 0 },
                       { "DRIVE", 0, 100, 35, P::percent, 0 }, { "NOISE", 0, 100, 0, P::percent, 0 }, {},
                       100, mk (0, 60, 35, 0) });
        return v;
    }
}

const FxInfo& fxInfo (int fx)
{
    static const std::vector<FxInfo> infos = makeInfos();
    return infos[(size_t) juce::jlimit (0, (int) numFx - 1, fx)];
}

const std::vector<Preset>& fxPresets (int fx)
{
    static const std::vector<std::vector<Preset>> all {
        { { "Quarter Tail", mk (0, 4, 45, 100, 0, 180, 9000, 0) }, { "Slow Moon", mk (1, 6, 55, 60, -2, 250, 4500, 0) },
          { "Clean Bounce", mk (2, 3, 40, 100, 0, 150, 16000, 0) }, { "Endless", mk (0, 5, 82, 100, -4, 300, 6000, 60) },
          { "Slap", mk (1, 0, 15, 30, 0, 120, 8000, 0) } },
        { { "Half Swell", mk (0, 3, 3, 16000) }, { "Bar Swell", mk (0, 4, 5, 12000, 1) }, { "Quick Pull", mk (1, 2, 1.2f, 16000) },
          { "Night Fog", mk (2, 5, 7, 5000, 2) }, { "Glass", mk (1, 4, 4, 16000) } },
        { { "Eighths", mk (1, 1, 17, 12) }, { "Machine", mk (2, 1, 17, 6) }, { "Triple Call", mk (0, 2, 3, 9) },
          { "Riser", mk (4, 2, 17, 18) }, { "Buzz", mk (3, 0, 17, 15) } },
        { { "Half Stop", mk (0, 2, 40, 0) }, { "Long Stop", mk (0, 4, 60, 0) }, { "Quick Brake", mk (0, 0, 20, 0) },
          { "Spin Up", mk (1, 2, 40, 0) }, { "Half Time", mk (2, 3, 0, 0) } },
        { { "Under Voice", mk (1, -12, 0, 30) }, { "Possessed", mk (0, -7, 4, 45, 1) }, { "Deep Layer", mk (1, -19, 2, 50, 2) },
          { "Beast", mk (0, -12, 8, 40, 2) }, { "Fifth Up", mk (1, 7, 0, 10, -4) } },
        { { "Tight Pair", mk (0, 100, 150, 0) }, { "Wide Hook", mk (1, 140, 180, 0) }, { "Chorus", mk (2, 120, 150, 0) },
          { "Subtle", mk (0, 50, 200, 0, -3) }, { "Drunk", mk (1, 280, 120, 0) } },
        { { "Old Phone", mk (0, 60, 35, 0) }, { "Dirty Line", mk (0, 85, 75, 25) }, { "FM Radio", mk (1, 40, 45, 10) },
          { "Megaphone", mk (2, 60, 80, 0) }, { "Far Away", mk (0, 100, 10, 40, -3) } }
    };
    return all[(size_t) juce::jlimit (0, (int) numFx - 1, fx)];
}

juce::String formatParam (const ParamInfo& p, float v)
{
    auto sign = [v] { return v > 0.04f ? "+" : ""; };
    switch (p.kind)
    {
        case P::percent:   return juce::String (juce::roundToInt (v)) + "%";
        case P::decibels:  return (p.min < 0 ? juce::String (sign()) + juce::String (std::abs (v) < 0.05f ? 0.0f : v, 1) : juce::String (juce::roundToInt (v))) + " dB";
        case P::hertz:     return juce::String (juce::roundToInt (v)) + " Hz";
        case P::kiloHertz: return juce::String (v / 1000.0f, 1) + " kHz";
        case P::seconds:   return juce::String (v, 1) + " s";
        case P::semitones: return juce::String (sign()) + juce::String (juce::roundToInt (v)) + " st";
        case P::number:    return juce::String (v, 1);
        case P::repeats:   return v > 16.5f ? juce::String ("all") : juce::String (juce::roundToInt (v));
        case P::none:      break;
    }
    return {};
}

double dialBeats (int fx, const FxSettings& s, double beatsPerBar)
{
    const auto& l = fxInfo (fx).lengths;
    if (l.empty())
        return 0.0;
    const double b = l[(size_t) juce::jlimit (0, (int) l.size() - 1, juce::roundToInt (s.dial))].beats;
    return b < 0 ? -b * beatsPerBar : b;
}

//==============================================================================
float Zone::shapeAt (double t) const
{
    if (shape.empty())
        return 1.0f;
    if (t <= shape.front().x)
        return shape.front().y;
    for (size_t i = 1; i < shape.size(); ++i)
    {
        if (t <= shape[i].x)
        {
            const float dx = shape[i].x - shape[i - 1].x;
            const float f = dx > 1.0e-6f ? (float) ((t - shape[i - 1].x) / dx) : 1.0f;
            return shape[i - 1].y + (shape[i].y - shape[i - 1].y) * f;
        }
    }
    return shape.back().y;
}

bool Zone::flatShape() const
{
    return std::all_of (shape.begin(), shape.end(), [] (const ShapePoint& p) { return p.y > 0.999f; });
}

//==============================================================================
Document::Document()
{
    for (int i = 0; i < numFx; ++i)
        defaults[(size_t) i] = fxInfo (i).defaults;
}

Zone* Document::find (int id)
{
    for (auto& z : zones) if (z.id == id) return &z;
    return nullptr;
}

const Zone* Document::find (int id) const
{
    for (auto& z : zones) if (z.id == id) return &z;
    return nullptr;
}

int Document::count (int fx) const
{
    return (int) std::count_if (zones.begin(), zones.end(), [fx] (const Zone& z) { return z.fx == fx; });
}

int Document::add (Zone z)
{
    z.id = nextId++;
    zones.push_back (z);
    return z.id;
}

void Document::remove (int id)
{
    zones.erase (std::remove_if (zones.begin(), zones.end(), [id] (const Zone& z) { return z.id == id; }), zones.end());
}

void Document::resolveOverlaps (int id)
{
    const auto* found = find (id);
    if (found == nullptr)
        return;
    const Zone me = *found;

    std::vector<Zone> kept;
    for (auto z : zones)
    {
        if (z.id != id && z.fx == me.fx && z.start < me.end && z.end > me.start)
        {
            if (z.start < me.start)       z.end = me.start;
            else if (z.end > me.end)      z.start = me.end;
            else                          continue;       // tapada del todo
            if (z.length() < 64)
                continue;
        }
        kept.push_back (z);
    }
    zones.swap (kept);
}

//==============================================================================
namespace
{
    void writeSettings (juce::XmlElement& e, const FxSettings& s)
    {
        e.setAttribute ("mode", s.mode);
        e.setAttribute ("dial", s.dial);
        e.setAttribute ("k1", s.k1);
        e.setAttribute ("k2", s.k2);
        e.setAttribute ("level", s.level);
        e.setAttribute ("x1", s.x1);
        e.setAttribute ("x2", s.x2);
        e.setAttribute ("x3", s.x3);
    }

    float readClamped (const juce::XmlElement& e, const char* name, float def, float lo, float hi)
    {
        const auto v = (float) e.getDoubleAttribute (name, def);
        return std::isfinite (v) ? juce::jlimit (lo, hi, v) : def;
    }

    FxSettings readSettings (const juce::XmlElement& e, int fx)
    {
        const auto& in = fxInfo (fx);
        FxSettings s = in.defaults;
        s.mode = juce::jlimit (0, (int) in.modes.size() - 1, e.getIntAttribute ("mode", s.mode));
        s.dial = in.lengths.empty() ? readClamped (e, "dial", s.dial, in.dial.min, in.dial.max)
                                    : readClamped (e, "dial", s.dial, 0.0f, (float) in.lengths.size() - 1.0f);
        s.k1 = readClamped (e, "k1", s.k1, in.k1.min, in.k1.max);
        if (in.k2.kind != ParamInfo::none)
            s.k2 = readClamped (e, "k2", s.k2, in.k2.min, in.k2.max);
        s.level = readClamped (e, "level", s.level, -24.0f, 12.0f);
        float* xs[] = { &s.x1, &s.x2, &s.x3 };
        const char* names[] = { "x1", "x2", "x3" };
        for (size_t i = 0; i < in.extras.size() && i < 3; ++i)
            *xs[i] = readClamped (e, names[i], *xs[i], in.extras[i].min, in.extras[i].max);
        return s;
    }
}

std::unique_ptr<juce::XmlElement> toXml (const Document& d)
{
    auto x = std::make_unique<juce::XmlElement> ("DOC");
    for (int i = 0; i < numFx; ++i)
    {
        auto* e = x->createNewChildElement ("DEFAULT");
        e->setAttribute ("fx", i);
        writeSettings (*e, d.defaults[(size_t) i]);
    }
    for (auto& z : d.zones)
    {
        auto* e = x->createNewChildElement ("ZONE");
        e->setAttribute ("fx", z.fx);
        e->setAttribute ("start", juce::String (z.start));
        e->setAttribute ("end", juce::String (z.end));
        e->setAttribute ("random", z.random);
        juce::StringArray pts;
        for (auto& p : z.shape)
            pts.add (juce::String (p.x, 4) + "," + juce::String (p.y, 4));
        e->setAttribute ("shape", pts.joinIntoString (" "));
        writeSettings (*e, z.s);
    }
    return x;
}

void fromXml (const juce::XmlElement& x, Document& out)
{
    Document d;
    for (auto* e : x.getChildIterator())
    {
        const int fx = e->getIntAttribute ("fx", -1);
        if (fx < 0 || fx >= numFx)
            continue;

        if (e->hasTagName ("DEFAULT"))
        {
            d.defaults[(size_t) fx] = readSettings (*e, fx);
        }
        else if (e->hasTagName ("ZONE"))
        {
            Zone z;
            z.fx = fx;
            z.start = juce::jmax ((juce::int64) 0, e->getStringAttribute ("start").getLargeIntValue());
            z.end = e->getStringAttribute ("end").getLargeIntValue();
            z.random = e->getBoolAttribute ("random");
            z.s = readSettings (*e, fx);

            std::vector<ShapePoint> pts;
            for (auto& t : juce::StringArray::fromTokens (e->getStringAttribute ("shape"), " ", ""))
                if (t.containsChar (','))
                    pts.push_back ({ juce::jlimit (0.0f, 1.0f, t.upToFirstOccurrenceOf (",", false, false).getFloatValue()),
                                     juce::jlimit (0.0f, 1.0f, t.fromFirstOccurrenceOf (",", false, false).getFloatValue()) });
            std::stable_sort (pts.begin(), pts.end(), [] (auto& a, auto& b) { return a.x < b.x; });
            if (pts.size() >= 2)
                z.shape = pts;

            if (z.end > z.start)
                d.add (z);
        }
    }
    out = d;
}
} // namespace jeyb
