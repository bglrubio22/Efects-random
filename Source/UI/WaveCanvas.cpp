#include "WaveCanvas.h"

namespace jeyb
{
using R = juce::Rectangle<float>;
using P2 = juce::Point<float>;

WaveCanvas::WaveCanvas (Ctx c) : ctx (c) {}

R WaveCanvas::rulerArea() const { return getLocalBounds().toFloat().removeFromTop (24.0f); }
R WaveCanvas::mapArea() const   { return getLocalBounds().toFloat().removeFromBottom (52.0f); }
R WaveCanvas::laneArea() const  { return getLocalBounds().toFloat().withTrimmedBottom (60.0f).removeFromBottom (56.0f); }
R WaveCanvas::waveArea() const  { return getLocalBounds().toFloat().withTrimmedTop (24.0f).withTrimmedBottom (124.0f); }

float WaveCanvas::xOf (double s) const
{
    return (float) ((s - ctx.p.ui.viewStart) / juce::jmax (1.0, ctx.p.ui.viewLength) * getWidth());
}
double WaveCanvas::sampleAt (float x) const
{
    return ctx.p.ui.viewStart + (double) x / juce::jmax (1, getWidth()) * ctx.p.ui.viewLength;
}
R WaveCanvas::zoneRect (const Zone& z) const
{
    const float a = xOf ((double) z.start), b = xOf ((double) z.end);
    return waveArea().withX (a).withWidth (juce::jmax (2.0f, b - a));
}

const Zone* WaveCanvas::zoneAt (P2 p, int preferFx) const
{
    const Zone* found = nullptr;
    const auto w = waveArea();
    if (p.y < w.getY() || p.y > w.getBottom())
        return nullptr;
    for (auto& z : ctx.p.doc().zones)
    {
        const auto r = zoneRect (z);
        if (p.x < r.getX() - 1 || p.x > r.getRight() + 1)
            continue;
        if (z.id == ctx.p.ui.zone)
            return &z;
        if (found == nullptr || z.fx == preferFx || (found->fx != preferFx && z.length() < found->length()))
            found = &z;
    }
    return found;
}

juce::int64 WaveCanvas::snapped (double s) const
{
    const auto n = (double) ctx.p.length();
    if (ctx.p.ui.snap && ! juce::ModifierKeys::currentModifiers.isCommandDown())
    {
        const auto& tl = ctx.p.timeline();
        if (ctx.p.ui.snapIndex < 4)
        {
            const double grid[] = { 1.0, 0.5, 0.25, 0.125 };
            const double g = grid[ctx.p.ui.snapIndex];
            s = tl.toSample (std::round (tl.toPpq (s) / g) * g);
        }
        else
        {
            double best = 1.0e18, v = s;
            for (auto& w : ctx.p.words())
                for (auto e : { w.start, w.end })
                    if (std::abs ((double) e - s) < best) { best = std::abs ((double) e - s); v = (double) e; }
            s = v;
        }
    }
    return (juce::int64) std::llround (juce::jlimit (0.0, n, s));
}

float WaveCanvas::peak (double from, double to) const
{
    const auto r = ctx.p.rendered();
    if (r == nullptr || r->peaks.empty())
        return 0.0f;
    const int a = juce::jmax (0, (int) (from / Rendered::peakBlock));
    const int b = juce::jmin ((int) r->peaks.size() - 1, juce::jmax (a, (int) (to / Rendered::peakBlock)));
    float m = 0;
    for (int i = a; i <= b; ++i)
        m = juce::jmax (m, r->peaks[(size_t) i]);
    return m;
}

void WaveCanvas::clampView()
{
    auto& u = ctx.p.ui;
    const double n = (double) juce::jmax ((juce::int64) 1, ctx.p.length());
    u.viewLength = juce::jlimit (juce::jmin (n, ctx.p.timeline().sampleRate * 0.15), n, u.viewLength);
    u.viewStart = juce::jlimit (0.0, n - u.viewLength, u.viewStart);
}

void WaveCanvas::zoom (float x, double f)
{
    auto& u = ctx.p.ui;
    const double at = sampleAt (x);
    u.viewLength *= f;
    clampView();
    u.viewStart = at - (double) x / getWidth() * u.viewLength;
    clampView();
    repaint();
}

void WaveCanvas::select (int id)
{
    ctx.p.ui.zone = id;
    if (const auto* z = ctx.p.doc().find (id))
        ctx.p.ui.fx = z->fx;
    ctx.p.edit ([] (Document&) {});
}

// El dial LENGTH de TAPE sigue el tamano de lo dibujado
void WaveCanvas::fitTape (Zone& z) const
{
    if (z.fx != fxTape)
        return;
    const auto& tl = ctx.p.timeline();
    const double beats = (double) z.length() / tl.samplesPerBeat();
    const int n = (int) fxInfo (fxTape).lengths.size();
    int i = 0;
    for (; i < n - 1; ++i)
    {
        z.s.dial = (float) i;
        if (dialBeats (fxTape, z.s, tl.beatsPerBar()) >= beats * 0.98)
            break;
    }
    z.s.dial = (float) i;
}

void WaveCanvas::deleteSelected()
{
    const int id = ctx.p.ui.zone;
    if (id == 0)
        return;
    ctx.p.beginEdit();
    ctx.p.edit ([id] (Document& d) { d.remove (id); });
}

P2 WaveCanvas::shapePos (const Zone& z, const ShapePoint& p) const
{
    const auto r = zoneRect (z).reduced (0, 10);
    return { r.getX() + p.x * r.getWidth(), r.getBottom() - p.y * r.getHeight() };
}

int WaveCanvas::shapePointAt (const Zone& z, P2 p) const
{
    for (size_t i = 0; i < z.shape.size(); ++i)
        if (shapePos (z, z.shape[i]).getDistanceFrom (p) < 10.0f)
            return (int) i;
    return -1;
}

//==============================================================================
void WaveCanvas::refresh()
{
    const double head = ctx.p.playheadSample();
    const auto cs = ctx.p.captureState();
    const bool busy = cs != CaptureTimeline::idle;
    const bool moving = std::abs (head - lastHead) > 0.5;

    // La vista sigue al cabezal
    if (moving && drag == Drag::none && ctx.p.hasAudio() && (ctx.p.isPreviewing() || ctx.p.hostPlaying())
        && head >= 0 && head < (double) ctx.p.length())
    {
        auto& u = ctx.p.ui;
        if (head > u.viewStart + u.viewLength || head < u.viewStart)
        {
            u.viewStart = head - u.viewLength * 0.05;
            clampView();
        }
    }
    if (moving || busy || lastBusy || lastRevision != ctx.p.revision)
        repaint();
    lastHead = head;
    lastBusy = busy;
    lastRevision = ctx.p.revision;
}

//==============================================================================
void WaveCanvas::paint (juce::Graphics& g)
{
    const auto cs = ctx.p.captureState();
    if (cs == CaptureTimeline::armed || cs == CaptureTimeline::recording)
        paintListening (g);
    else if (! ctx.p.hasAudio())
        paintEmpty (g);
    else
    {
        paintRuler (g);
        {
            juce::Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (waveArea().getSmallestIntegerContainer());

            // Las seleccionadas, encima
            for (auto& z : ctx.p.doc().zones)
                if (z.id != ctx.p.ui.zone)
                    paintZone (g, z, false);
            if (const auto* z = ctx.p.doc().find (ctx.p.ui.zone))
                paintZone (g, *z, true);
            paintBars (g);

            if (const auto* z = ctx.p.doc().find (ctx.p.ui.zone))
            {
                const auto r = zoneRect (*z).reduced (0, 1);
                g.setColour (Palette::white);
                g.drawRoundedRectangle (r, 4.0f, 2.0f);
                for (float x : { r.getX(), r.getRight() })
                {
                    g.setColour (Palette::mainPurple);
                    g.fillEllipse (R (11, 11).withCentre ({ x, r.getY() + 7 }));
                    g.setColour (Palette::white);
                    g.drawEllipse (R (11, 11).withCentre ({ x, r.getY() + 7 }), 2.0f);
                }
                if (ctx.p.ui.shape)
                {
                    juce::Path line;
                    for (size_t i = 0; i < z->shape.size(); ++i)
                    {
                        const auto q = shapePos (*z, z->shape[i]);
                        i == 0 ? line.startNewSubPath (q) : line.lineTo (q);
                    }
                    g.setColour (Palette::white);
                    g.strokePath (line, juce::PathStrokeType (2.0f));
                    for (auto& p : z->shape)
                    {
                        g.setColour (Palette::white);
                        g.fillEllipse (R (9, 9).withCentre (shapePos (*z, p)));
                    }
                }
            }
        }

        // Carriles: un efecto por linea
        const auto l = laneArea();
        const float step = l.getHeight() / (float) numFx;
        for (int i = 0; i < numFx; ++i)
        {
            const float y = l.getY() + step * ((float) i + 0.5f);
            g.setColour (Palette::white.withAlpha (i == ctx.p.ui.fx ? 0.30f : 0.13f));
            g.fillRect (l.getX(), y - 0.75f, l.getWidth(), 1.5f);
        }
        for (auto& z : ctx.p.doc().zones)
        {
            const float a = juce::jmax (0.0f, xOf ((double) z.start)), b = juce::jmin (l.getWidth(), xOf ((double) z.end));
            if (b <= a)
                continue;
            const float y = l.getY() + step * ((float) z.fx + 0.5f);
            g.setColour (z.id == ctx.p.ui.zone ? Palette::white : Palette::fx (z.fx).interpolatedWith (Palette::neonPurple, z.fx == fxDemon ? 0.5f : 0.0f));
            g.fillRoundedRectangle (a, y - 2.2f, b - a, 4.4f, 2.2f);
        }

        // Cabezal
        const double head = ctx.p.playheadSample();
        const float hx = xOf (head);
        if (head >= 0 && hx >= 0 && hx <= (float) getWidth())
        {
            const auto w = waveArea();
            g.setColour (Palette::white);
            g.fillRect (hx - 0.75f, rulerArea().getY() + 8, 1.5f, w.getBottom() - rulerArea().getY() - 8);
            juce::Path t;
            t.addTriangle (hx - 6, rulerArea().getY() + 2, hx + 6, rulerArea().getY() + 2, hx, rulerArea().getY() + 12);
            g.fillPath (t);
            const float dash[] = { 3.0f, 3.0f };
            g.drawDashedLine ({ hx, w.getBottom(), hx, laneArea().getBottom() }, dash, 2, 1.5f);
        }
        paintMap (g);
    }

    if (ctx.p.ui.confirmListen)
        paintConfirm (g);

    if (dropHighlight)
    {
        g.setColour (Palette::neonPurple.withAlpha (0.18f));
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 10.0f);
        g.setColour (Palette::neonPurple);
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1.5f), 10.0f, 2.5f);
    }
}

void WaveCanvas::paintEmpty (juce::Graphics& g)
{
    const auto w = getLocalBounds().toFloat();
    // Onda de adorno, muy tenue
    g.setColour (Palette::white.withAlpha (0.07f));
    for (int i = 0; i < getWidth() / 6; ++i)
    {
        const float h = (0.25f + 0.75f * std::abs (std::sin ((float) i * 0.11f) * std::sin ((float) i * 0.43f + 1.0f))) * w.getHeight() * 0.36f;
        g.fillRoundedRectangle ((float) i * 6.0f, w.getCentreY() - h, 2.4f, h * 2, 1.2f);
    }
    g.setColour (Palette::white);
    g.setFont (ctx.lf.makeFont (21.0f));
    g.drawText (utf8 ("Pulsa LISTEN y dale al play en tu DAW"), w.withSizeKeepingCentre (700, 30).translated (0, -16), juce::Justification::centred, false);
    g.setColour (Palette::white.withAlpha (0.6f));
    g.setFont (ctx.lf.makeFont (14.0f));
    g.drawText (utf8 ("o arrastra aquí un archivo con tu voz"), w.withSizeKeepingCentre (700, 24).translated (0, 16), juce::Justification::centred, false);
}

void WaveCanvas::paintListening (juce::Graphics& g)
{
    const auto w = getLocalBounds().toFloat();
    const bool rec = ctx.p.captureState() == CaptureTimeline::recording;
    const double secs = ctx.p.captureData().getSeconds();

    if (rec)
    {
        const double sr = juce::jmax (1.0, ctx.p.getSampleRate());
        const int bars = getWidth() / 4;
        const double span = juce::jmax (8.0, secs) / bars * sr;
        g.setColour (Palette::white);
        for (int i = 0; i < bars; ++i)
        {
            const float p = ctx.p.captureData().peakAt ((int) (i * span), juce::jmax (1, (int) span));
            const float h = juce::jmax (1.0f, juce::jmin (1.0f, p) * w.getHeight() * 0.3f);
            g.fillRoundedRectangle ((float) i * 4.0f, w.getCentreY() - h, 2.0f, h * 2, 1.0f);
        }
    }

    const float pulse = 0.5f + 0.5f * (float) std::sin (juce::Time::getMillisecondCounterHiRes() * 0.005);
    const auto pill = w.withSizeKeepingCentre (rec ? 230.0f : 420.0f, 46.0f).withY (rec ? 18.0f : w.getCentreY() - 23.0f);
    g.setColour (Palette::neonPurple.withAlpha (0.15f + 0.2f * pulse));
    g.fillRoundedRectangle (pill.expanded (5.0f), 28.0f);
    g.setColour (Palette::mainPurple);
    g.fillRoundedRectangle (pill, 23.0f);
    g.setColour (Palette::white);
    g.setFont (ctx.lf.makeFont (15.0f));
    g.drawText (rec ? utf8 ("Grabando  ") + juce::String ((int) secs / 60) + ":" + juce::String ((int) secs % 60).paddedLeft ('0', 2)
                    : utf8 ("Preparado: dale al play en tu DAW"), pill, juce::Justification::centred, false);
}

void WaveCanvas::paintRuler (juce::Graphics& g)
{
    const auto r = rulerArea();
    const auto& tl = ctx.p.timeline();
    const double bpb = tl.beatsPerBar();
    const double pxPerBeat = tl.samplesPerBeat() / juce::jmax (1.0, ctx.p.ui.viewLength) * getWidth();
    int every = 1;                          // compases entre numeros
    while (pxPerBeat * bpb * every < 34.0)
        every *= 2;

    const double first = std::floor (tl.toPpq (ctx.p.ui.viewStart) / bpb) * bpb;
    const double last = tl.toPpq (ctx.p.ui.viewStart + ctx.p.ui.viewLength);
    const auto w = waveArea();
    g.setFont (ctx.lf.makeFont (11.0f));
    for (double b = first; b <= last; b += pxPerBeat >= 9.0 ? 1.0 : bpb)
    {
        const float x = xOf (tl.toSample (b));
        const int bar = (int) std::floor (b / bpb + 1.0e-6);
        const bool isBar = std::abs (b - bar * bpb) < 1.0e-4;
        if (isBar && bar % every == 0)
        {
            g.setColour (Palette::white.withAlpha (0.8f));
            g.fillRect (x, r.getBottom() - 12, 1.2f, 12.0f);
            g.drawText (juce::String (bar + 1), R (x + 4, r.getY() + 4, 40, 14), juce::Justification::centredLeft, false);
            g.setColour (Palette::white.withAlpha (0.07f));
            g.fillRect (x, w.getY(), 1.0f, w.getHeight());
        }
        else if (! isBar || every == 1)
        {
            g.setColour (Palette::white.withAlpha (0.35f));
            g.fillRect (x, r.getBottom() - 5, 1.0f, 5.0f);
        }
    }
    g.setColour (Palette::white.withAlpha (0.35f));
    g.fillRect (r.getX(), r.getBottom() - 1, r.getWidth(), 1.0f);
}

void WaveCanvas::paintZone (juce::Graphics& g, const Zone& z, bool selected)
{
    const auto r = zoneRect (z);
    const auto& tl = ctx.p.timeline();
    const auto lead = leadSamples (z, tl);
    const float lx = xOf ((double) (z.start - lead));
    if (r.getRight() < 0 || juce::jmin (r.getX(), lx) > (float) getWidth())
        return;

    const bool on = ctx.p.onParam (z.fx)->getValue() > 0.5f;
    const auto tone = Palette::fx (z.fx);
    const bool lightTone = z.fx == fxStutter || z.fx == fxPhone || z.fx == fxDoubler;   // la onda blanca tiene que verse encima
    const float k = (selected ? 0.85f : 0.55f) * (on ? 1.0f : 0.35f) * (lightTone ? 0.62f : 1.0f);

    if (z.fx == fxReverse)
    {
        juce::ColourGradient grad (tone.withAlpha (0.0f), lx, 0, tone.withAlpha (k), r.getX(), 0, false);
        g.setGradientFill (grad);
        g.fillRect (R (lx, r.getY(), r.getX() - lx, r.getHeight()));
    }
    else if (z.fx == fxStutter)
    {
        for (auto& s : stutterSlices (z, tl))
        {
            const float a = xOf ((double) s.first), b = xOf ((double) (s.first + s.second));
            g.setColour (tone.withAlpha (k * 0.35f));
            g.fillRect (a + 0.5f, r.getY(), juce::jmax (1.0f, b - a - 1.5f), r.getHeight());
            g.setColour (tone.withAlpha (on ? 1.0f : 0.4f));
            g.fillRoundedRectangle (a + 1, r.getY() + 2, juce::jmax (1.5f, b - a - 3), 4.0f, 2.0f);
        }
    }

    g.setColour (tone.withAlpha (k));
    g.fillRect (r);

    juce::Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (r.getSmallestIntegerContainer());
    const auto mark = (lightTone ? Palette::darkPurple : Palette::white).withAlpha (on ? 0.28f : 0.12f);
    g.setColour (mark);
    switch (z.fx)
    {
        case fxThrow:
            for (int i = 0; i < 40; ++i)
            {
                const float x = r.getRight() - 4.0f - (float) i * 7.0f;
                if (x < r.getX()) break;
                g.setColour (mark.withMultipliedAlpha (juce::jmax (0.15f, 1.0f - (float) i * 0.14f)));
                g.fillRect (x, r.getY(), 2.5f, r.getHeight());
            }
            break;
        case fxStutter:
            for (float x = r.getX() + 6; x < r.getRight(); x += 12)
                g.fillRect (x, r.getY(), 6.0f, r.getHeight());
            break;
        case fxTape:
            for (float x = r.getX() - r.getHeight(); x < r.getRight(); x += 11)
                g.drawLine (x, r.getBottom(), x + r.getHeight(), r.getY(), 2.0f);
            {
                // Curva de velocidad
                juce::Path p;
                const float y0 = r.getY() + 14, y1 = r.getBottom() - 10;
                if (z.s.mode == 0)      { p.startNewSubPath (r.getX(), y0); p.quadraticTo (r.getRight(), y0, r.getRight() - 1, y1); }
                else if (z.s.mode == 1) { p.startNewSubPath (r.getX(), y1); p.quadraticTo (r.getX(), y0, r.getRight(), y0); }
                else                    { p.startNewSubPath (r.getX(), (y0 + y1) * 0.5f); p.lineTo (r.getRight(), (y0 + y1) * 0.5f); }
                g.setColour (Palette::white.withAlpha (on ? 0.9f : 0.3f));
                g.strokePath (p, juce::PathStrokeType (2.0f));
            }
            break;
        case fxDemon:
            g.setColour (Palette::neonPurple.withAlpha (on ? 0.9f : 0.3f));
            g.drawRect (r, 2.0f);
            break;
        case fxDoubler:
            g.setColour (Palette::white.withAlpha (on ? 0.55f : 0.2f));
            g.drawRoundedRectangle (r.reduced (4, 14).translated (-2, -4), 5, 1.5f);
            g.drawRoundedRectangle (r.reduced (4, 14).translated (2, 4), 5, 1.5f);
            break;
        case fxPhone:
        {
            juce::Path dots;
            for (float y = r.getY() + 7; y < r.getBottom(); y += 11)
                for (float x = r.getX() + 5; x < r.getRight(); x += 11)
                    dots.addEllipse (x, y, 3.4f, 3.4f);
            g.fillPath (dots);
            break;
        }
        default: break;
    }

    g.setColour (tone.interpolatedWith (Palette::white, 0.25f).withAlpha (on ? 1.0f : 0.4f));
    g.fillRect (r.withHeight (3.0f));
    if (r.getWidth() > 20)
        drawFxIcon (g, z.fx, R (13, 13).withPosition (r.getX() + 5, r.getBottom() - 19), Palette::white.withAlpha (on ? 0.95f : 0.4f));
}

void WaveCanvas::paintBars (juce::Graphics& g)
{
    const auto w = waveArea();
    const float cy = w.getCentreY(), half = w.getHeight() * 0.44f;
    const auto& u = ctx.p.ui;
    // Las barras van ancladas al audio, para que no bailen al desplazarse
    const double step = juce::jmax (1.0, u.viewLength / getWidth() * 4.0);

    float top = 0.05f;
    if (const auto r = ctx.p.rendered())
        for (size_t i = 0; i < r->peaks.size(); i += 4)
            top = juce::jmax (top, r->peaks[i]);
    const float norm = 1.0f / juce::jmin (1.0f, top * 1.05f);

    juce::Path white, tinted;
    const auto& zones = ctx.p.doc().zones;
    const double from = std::floor (u.viewStart / step) * step;
    for (double s = from; s < u.viewStart + u.viewLength; s += step)
    {
        const float x = xOf (s);
        const float h = juce::jmax (1.0f, std::pow (juce::jmin (1.0f, peak (s, s + step * 0.8) * norm), 0.8f) * half);
        const auto mid = (juce::int64) (s + step * 0.5);
        const bool in = std::any_of (zones.begin(), zones.end(), [mid] (const Zone& z) { return mid >= z.start && mid < z.end; });
        (in ? tinted : white).addRoundedRectangle (x, cy - h, 2.2f, h * 2.0f, 1.1f);
    }
    g.setColour (Palette::lavenderTop.withAlpha (0.82f));
    g.fillPath (white);
    g.setColour (Palette::white);
    g.fillPath (tinted);
}

void WaveCanvas::paintMap (juce::Graphics& g)
{
    const auto m = mapArea();
    g.setColour (Palette::nightPurple);
    g.fillRoundedRectangle (m, 8.0f);
    const double n = (double) juce::jmax ((juce::int64) 1, ctx.p.length());
    juce::Path p;
    float top = 0.05f;
    if (const auto r = ctx.p.rendered())
        for (size_t i = 0; i < r->peaks.size(); i += 4)
            top = juce::jmax (top, r->peaks[i]);
    for (float x = 2; x < m.getWidth() - 2; x += 3)
    {
        const double s = x / m.getWidth() * n;
        const float h = juce::jmax (0.6f, juce::jmin (1.0f, peak (s, s + 3.0 / m.getWidth() * n) / top) * (m.getHeight() * 0.36f));
        p.addRectangle (x, m.getCentreY() - 3 - h, 1.6f, h * 2);
    }
    g.setColour (Palette::white.withAlpha (0.55f));
    g.fillPath (p);
    for (auto& z : ctx.p.doc().zones)
    {
        g.setColour (Palette::fx (z.fx).interpolatedWith (Palette::neonPurple, 0.35f));
        g.fillRoundedRectangle ((float) ((double) z.start / n) * m.getWidth(), m.getBottom() - 7, juce::jmax (3.0f, (float) ((double) z.length() / n) * m.getWidth()), 3.5f, 1.7f);
    }
    const auto v = R ((float) (ctx.p.ui.viewStart / n) * m.getWidth(), m.getY(), (float) (ctx.p.ui.viewLength / n) * m.getWidth(), m.getHeight()).reduced (1.0f);
    g.setColour (Palette::white.withAlpha (0.10f));
    g.fillRoundedRectangle (v, 7.0f);
    g.setColour (Palette::white.withAlpha (0.85f));
    g.drawRoundedRectangle (v, 7.0f, 1.6f);

    const double head = ctx.p.playheadSample();
    if (head >= 0 && head <= n)
        g.fillRect ((float) (head / n) * m.getWidth(), m.getY() + 3, 1.2f, m.getHeight() - 6);
}

R WaveCanvas::confirmButton (int i) const
{
    const auto c = waveArea().getCentre();
    return R (170, 36).withCentre ({ c.x + (i == 0 ? -92.0f : 92.0f), c.y + 22 });
}

void WaveCanvas::paintConfirm (juce::Graphics& g)
{
    g.setColour (Palette::canvas.withAlpha (0.85f));
    g.fillRect (getLocalBounds());
    g.setColour (Palette::white);
    g.setFont (ctx.lf.makeFont (17.0f));
    const auto c = waveArea().getCentre();
    g.drawText (utf8 ("Una captura nueva borra la voz y los efectos dibujados."), R (700, 30).withCentre ({ c.x, c.y - 28 }), juce::Justification::centred, false);
    g.setFont (ctx.lf.makeFont (13.0f));
    for (int i = 0; i < 2; ++i)
    {
        const auto b = confirmButton (i);
        g.setColour (i == 0 ? Palette::white.withAlpha (0.14f) : Palette::mainPurple);
        g.fillRoundedRectangle (b, 18.0f);
        g.setColour (Palette::white);
        g.drawText (i == 0 ? "Cancelar" : "Capturar de nuevo", b, juce::Justification::centred, false);
    }
}

//==============================================================================
void WaveCanvas::zoneMenu (int id)
{
    juce::PopupMenu m;
    m.addSectionHeader ("SHAPE");
    m.addItem (1, "Plana");
    m.addItem (2, "Entra poco a poco");
    m.addItem (3, "Sale poco a poco");
    m.addItem (4, "Campana");
    m.addSeparator();
    m.addItem (5, "Duplicar");
    m.addItem (6, "Borrar");
    m.setLookAndFeel (&ctx.lf);
    juce::Component::SafePointer<WaveCanvas> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [safe, id] (int r)
    {
        if (safe == nullptr || r == 0 || safe->ctx.p.doc().find (id) == nullptr)
            return;
        auto& p = safe->ctx.p;
        p.beginEdit();
        p.edit ([&] (Document& d)
        {
            auto* z = d.find (id);
            if (r == 1) z->shape = { { 0, 1 }, { 1, 1 } };
            if (r == 2) z->shape = { { 0, 0 }, { 1, 1 } };
            if (r == 3) z->shape = { { 0, 1 }, { 1, 0 } };
            if (r == 4) z->shape = { { 0, 0 }, { 0.5f, 1 }, { 1, 0 } };
            if (r == 5)
            {
                Zone c = *z;
                const auto len = c.length();
                c.start = juce::jmin (c.end, juce::jmax ((juce::int64) 0, p.length() - len));
                c.end = c.start + len;
                c.random = false;
                const int nid = d.add (c);
                d.resolveOverlaps (nid);
                p.ui.zone = nid;
            }
            if (r == 6) d.remove (id);
        });
        if (r >= 2 && r <= 4)
            p.ui.shape = true;
    });
}

void WaveCanvas::mouseDown (const juce::MouseEvent& e)
{
    drag = Drag::none;
    editStarted = false;
    auto& p = ctx.p;

    if (p.ui.confirmListen)
    {
        if (confirmButton (1).contains (e.position))      p.toggleListen();
        else                                              p.ui.confirmListen = false;
        repaint();
        return;
    }
    if (! p.hasAudio() || p.captureState() != CaptureTimeline::idle)
        return;

    if (mapArea().contains (e.position))
    {
        const double n = (double) p.length();
        const float a = (float) (p.ui.viewStart / n) * (float) getWidth(), b = a + (float) (p.ui.viewLength / n) * (float) getWidth();
        if (std::abs (e.position.x - a) < 6)        drag = Drag::mapLeft;
        else if (std::abs (e.position.x - b) < 6)   drag = Drag::mapRight;
        else
        {
            drag = Drag::map;
            if (e.position.x < a || e.position.x > b)
                p.ui.viewStart = e.position.x / getWidth() * n - p.ui.viewLength * 0.5;
            clampView();
            dragOffset = e.position.x / getWidth() * n - p.ui.viewStart;
        }
        repaint();
        return;
    }

    if (e.position.y < waveArea().getY() || e.position.y > waveArea().getBottom())
    {
        drag = Drag::cursor;
        p.setCursor ((juce::int64) sampleAt (e.position.x));
        return;
    }

    const auto* hit = zoneAt (e.position, p.ui.fx);

    if (e.mods.isPopupMenu())
    {
        if (hit != nullptr)
        {
            const int id = hit->id;
            select (id);
            zoneMenu (id);
        }
        return;
    }

    if (p.ui.tool == Tool::eraser)
    {
        drag = Drag::erase;
        mouseDrag (e);
        return;
    }
    if (p.ui.tool == Tool::scissors)
    {
        if (hit != nullptr)
        {
            const auto cut = juce::jlimit (hit->start, hit->end, snapped (sampleAt (e.position.x)));
            const int id = hit->id;
            if (cut - hit->start > 256 && hit->end - cut > 256)
            {
                p.beginEdit();
                p.edit ([id, cut] (Document& d)
                {
                    auto* z = d.find (id);
                    Zone b = *z;
                    b.start = cut;
                    z->end = cut;
                    d.add (b);
                });
            }
        }
        return;
    }
    if (p.ui.tool == Tool::dropper)
    {
        if (hit == nullptr)
        {
            p.ui.copied = false;
            return;
        }
        if (! p.ui.copied || p.ui.copiedFx != hit->fx)
        {
            p.ui.copied = true;
            p.ui.copiedSettings = hit->s;
            p.ui.copiedFx = hit->fx;
            select (hit->id);
            p.say (utf8 ("Ajustes copiados. Pulsa otra zona de ") + fxInfo (hit->fx).name + ".");
        }
        else
        {
            const int id = hit->id;
            p.beginEdit();
            p.edit ([id, s = p.ui.copiedSettings] (Document& d) { d.find (id)->s = s; });
            select (id);
            p.say ("Ajustes pegados.");
        }
        return;
    }

    // Lapiz
    dragStartSample = sampleAt (e.position.x);
    if (hit != nullptr && (hit->id == p.ui.zone || hit->fx == p.ui.fx))
    {
        if (hit->id != p.ui.zone)
            select (hit->id);
        const auto* z = p.doc().find (p.ui.zone);
        dragId = z->id;
        original = *z;
        const auto r = zoneRect (*z);
        if (p.ui.shape && (dragPoint = shapePointAt (*z, e.position)) >= 0)
            drag = Drag::shapePoint;
        else if (std::abs (e.position.x - r.getX()) < juce::jmin (7.0f, r.getWidth() * 0.3f + 2))
            drag = Drag::left;
        else if (std::abs (e.position.x - r.getRight()) < juce::jmin (7.0f, r.getWidth() * 0.3f + 2))
            drag = Drag::right;
        else
            drag = Drag::move;
    }
    else
    {
        drag = Drag::pending;       // sobre una zona de otro efecto: clic = elegir, arrastrar = dibujar encima
        dragId = hit != nullptr ? hit->id : 0;
    }
    repaint();
}

void WaveCanvas::mouseDrag (const juce::MouseEvent& e)
{
    auto& p = ctx.p;
    hover = e.position;
    const double s = sampleAt (e.position.x);
    const double n = (double) p.length();

    auto start = [&] { if (! editStarted) { editStarted = true; p.beginEdit(); } };

    switch (drag)
    {
        case Drag::none: return;
        case Drag::cursor:
            p.setCursor ((juce::int64) s);
            break;
        case Drag::map:
            p.ui.viewStart = e.position.x / getWidth() * n - dragOffset;
            clampView();
            repaint();
            break;
        case Drag::mapLeft:
        {
            const double endS = p.ui.viewStart + p.ui.viewLength;
            p.ui.viewStart = juce::jlimit (0.0, endS - p.timeline().sampleRate * 0.15, e.position.x / getWidth() * n);
            p.ui.viewLength = endS - p.ui.viewStart;
            clampView();
            repaint();
            break;
        }
        case Drag::mapRight:
            p.ui.viewLength = juce::jlimit (0.0, n - p.ui.viewStart, e.position.x / getWidth() * n - p.ui.viewStart);
            clampView();
            repaint();
            break;
        case Drag::erase:
            if (const auto* z = zoneAt (e.position, p.ui.fx))
            {
                start();
                const int id = z->id;
                p.edit ([id] (Document& d) { d.remove (id); });
            }
            break;
        case Drag::pending:
        {
            if (e.getDistanceFromDragStartX() == 0 || std::abs (e.getDistanceFromDragStartX()) < 3)
                return;
            start();
            Zone z;
            z.fx = p.ui.fx;
            z.s = p.doc().defaults[(size_t) z.fx];
            z.start = snapped (dragStartSample);
            z.end = z.start + 1;
            p.edit ([&] (Document& d) { dragId = d.add (z); });
            p.ui.zone = dragId;
            drag = Drag::create;
            [[fallthrough]];
        }
        case Drag::create:
        {
            auto a = snapped (juce::jmin (dragStartSample, s)), b = snapped (juce::jmax (dragStartSample, s));
            p.edit ([&] (Document& d)
            {
                if (auto* z = d.find (dragId))
                {
                    z->start = a;
                    z->end = juce::jmax (a + 1, b);
                    fitTape (*z);
                }
            });
            break;
        }
        case Drag::left:
        case Drag::right:
        case Drag::move:
        {
            if (! e.mouseWasDraggedSinceMouseDown())
                return;
            start();
            if (drag == Drag::move && e.mods.isAltDown() && dragId == original.id)
            {
                p.edit ([&] (Document& d) { Zone c = original; c.random = false; dragId = d.add (c); });
                p.ui.zone = dragId;
            }
            p.edit ([&] (Document& d)
            {
                auto* z = d.find (dragId);
                if (z == nullptr)
                    return;
                const auto minLen = (juce::int64) (p.timeline().sampleRate * 0.02);
                if (drag == Drag::left)
                    z->start = juce::jmin (snapped (s), original.end - minLen);
                else if (drag == Drag::right)
                    z->end = juce::jmax (snapped (s), original.start + minLen);
                else
                {
                    const auto len = original.length();
                    z->start = juce::jlimit ((juce::int64) 0, juce::jmax ((juce::int64) 0, p.length() - len), snapped ((double) original.start + s - dragStartSample));
                    z->end = z->start + len;
                }
                z->random = false;
                if (drag != Drag::move)
                    fitTape (*z);
            });
            break;
        }
        case Drag::shapePoint:
            start();
            p.edit ([&] (Document& d)
            {
                auto* z = d.find (dragId);
                if (z == nullptr || dragPoint >= (int) z->shape.size())
                    return;
                const auto r = zoneRect (*z).reduced (0, 10);
                auto& q = z->shape[(size_t) dragPoint];
                q.y = juce::jlimit (0.0f, 1.0f, (r.getBottom() - e.position.y) / r.getHeight());
                if (dragPoint > 0 && dragPoint + 1 < (int) z->shape.size())
                    q.x = juce::jlimit (z->shape[(size_t) dragPoint - 1].x, z->shape[(size_t) dragPoint + 1].x, (e.position.x - r.getX()) / r.getWidth());
            });
            break;
    }
}

void WaveCanvas::mouseUp (const juce::MouseEvent& e)
{
    auto& p = ctx.p;
    const auto was = drag;
    drag = Drag::none;

    if (was == Drag::pending)
    {
        if (dragId != 0)
            select (dragId);
        else if (e.getNumberOfClicks() == 1)
        {
            if (p.ui.zone != 0)
                select (0);         // primer clic fuera: soltar la seleccion
            else
            {
                // Clic simple: una negra
                Zone z;
                z.fx = p.ui.fx;
                z.s = p.doc().defaults[(size_t) z.fx];
                z.start = snapped (dragStartSample);
                z.end = juce::jmin (p.length(), z.start + (juce::int64) p.timeline().samplesPerBeat());
                if (z.length() > 256)
                {
                    fitTape (z);
                    p.beginEdit();
                    p.edit ([&] (Document& d) { const int id = d.add (z); d.resolveOverlaps (id); p.ui.zone = id; });
                }
            }
        }
    }
    else if (was == Drag::create || was == Drag::move || was == Drag::left || was == Drag::right)
    {
        if (editStarted)
        {
            const int id = dragId;
            const auto minLen = (juce::int64) (p.timeline().sampleRate * 0.02);
            p.edit ([id, minLen] (Document& d)
            {
                const auto* z = d.find (id);
                if (z != nullptr && z->length() < minLen)
                    d.remove (id);
                else
                    d.resolveOverlaps (id);
            });
        }
    }
    repaint();
}

void WaveCanvas::mouseMove (const juce::MouseEvent& e)
{
    hover = e.position;
    auto shapeCursor = juce::MouseCursor::NormalCursor;
    if (ctx.p.hasAudio() && ! ctx.p.ui.confirmListen)
    {
        if (waveArea().contains (e.position))
        {
            shapeCursor = ctx.p.ui.tool == Tool::pencil ? juce::MouseCursor::CrosshairCursor : juce::MouseCursor::PointingHandCursor;
            if (ctx.p.ui.tool == Tool::pencil)
                if (const auto* z = ctx.p.doc().find (ctx.p.ui.zone))
                {
                    const auto r = zoneRect (*z);
                    if (std::abs (e.position.x - r.getX()) < 7 || std::abs (e.position.x - r.getRight()) < 7)
                        shapeCursor = juce::MouseCursor::LeftRightResizeCursor;
                    else if (r.contains (e.position))
                        shapeCursor = juce::MouseCursor::DraggingHandCursor;
                }
        }
        else if (mapArea().contains (e.position))
            shapeCursor = juce::MouseCursor::DraggingHandCursor;
    }
    setMouseCursor (shapeCursor);
}

void WaveCanvas::mouseExit (const juce::MouseEvent&) { hover = { -1, -1 }; }

void WaveCanvas::mouseDoubleClick (const juce::MouseEvent& e)
{
    auto& p = ctx.p;
    if (mapArea().contains (e.position))
    {
        p.ui.viewStart = 0;
        p.ui.viewLength = (double) p.length();
        repaint();
        return;
    }
    const auto* z = p.doc().find (p.ui.zone);
    if (! p.ui.shape || z == nullptr || ! zoneRect (*z).contains (e.position))
        return;
    const int at = shapePointAt (*z, e.position), id = z->id;
    const auto r = zoneRect (*z).reduced (0, 10);
    const ShapePoint q { juce::jlimit (0.0f, 1.0f, (e.position.x - r.getX()) / r.getWidth()),
                         juce::jlimit (0.0f, 1.0f, (r.getBottom() - e.position.y) / r.getHeight()) };
    p.beginEdit();
    p.edit ([&] (Document& d)
    {
        auto& s = d.find (id)->shape;
        if (at > 0 && at + 1 < (int) s.size())
            s.erase (s.begin() + at);
        else if (at < 0)
            s.insert (std::upper_bound (s.begin(), s.end(), q, [] (const ShapePoint& a, const ShapePoint& b) { return a.x < b.x; }), q);
    });
}

void WaveCanvas::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (! ctx.p.hasAudio())
        return;
    if (e.mods.isCommandDown() || e.mods.isCtrlDown())
    {
        zoom (e.position.x, std::pow (2.0, -(double) w.deltaY * 1.6));
        return;
    }
    const double d = std::abs (w.deltaX) > std::abs (w.deltaY) ? -w.deltaX : -w.deltaY;
    ctx.p.ui.viewStart += d * ctx.p.ui.viewLength * 0.35;
    clampView();
    repaint();
}

void WaveCanvas::mouseMagnify (const juce::MouseEvent& e, float f)
{
    if (ctx.p.hasAudio() && f > 0.0f)
        zoom (e.position.x, 1.0 / (double) f);
}
} // namespace jeyb
