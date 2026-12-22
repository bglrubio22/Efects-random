#include "Controls.h"

namespace jeyb
{
namespace
{
    using R = juce::Rectangle<float>;
    constexpr float pi = juce::MathConstants<float>::pi;

    void stroke (juce::Graphics& g, const juce::Path& p, float w)
    {
        g.strokePath (p, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}

void drawFxIcon (juce::Graphics& g, int fx, R a, juce::Colour c)
{
    g.setColour (c);
    const float x = a.getX(), y = a.getY(), w = a.getWidth(), h = a.getHeight(), cx = a.getCentreX(), cy = a.getCentreY();
    juce::Path p;
    switch (fx)
    {
        case fxThrow:
            for (int i = 0; i < 3; ++i)
            {
                juce::Path q;
                const float r = w * (0.2f + 0.24f * (float) i);
                q.addCentredArc (x + w * 0.12f, cy, r, r, 0, pi * 0.22f, pi * 0.78f, true);
                g.setColour (c.withMultipliedAlpha (1.0f - 0.27f * (float) i));
                stroke (g, q, w * 0.12f);
            }
            g.setColour (c);
            g.fillEllipse (x, cy - w * 0.11f, w * 0.22f, w * 0.22f);
            break;
        case fxReverse:
            p.startNewSubPath (x + w * 0.45f, y + h * 0.15f);
            p.lineTo (x + w * 0.08f, cy);
            p.lineTo (x + w * 0.45f, y + h * 0.85f);
            p.closeSubPath();
            g.fillPath (p);
            g.fillRoundedRectangle (x + w * 0.4f, cy - h * 0.09f, w * 0.55f, h * 0.18f, h * 0.09f);
            break;
        case fxStutter:
            for (int i = 0; i < 4; ++i)
            {
                const float bh = h * (0.35f + 0.2f * (float) i);
                g.fillRoundedRectangle (x + w * (0.04f + 0.25f * (float) i), cy - bh * 0.5f, w * 0.15f, bh, w * 0.06f);
            }
            break;
        case fxTape:
            for (float s : { 0.26f, 0.74f })
                g.drawEllipse (R (w * 0.36f, w * 0.36f).withCentre ({ x + w * s, y + h * 0.42f }), w * 0.11f);
            g.fillRoundedRectangle (x + w * 0.14f, y + h * 0.72f, w * 0.72f, h * 0.12f, h * 0.06f);
            break;
        case fxDemon:
            p.startNewSubPath (x + w * 0.08f, y + h * 0.05f);
            p.quadraticTo (x + w * 0.05f, y + h * 0.45f, x + w * 0.3f, y + h * 0.45f);
            p.quadraticTo (cx, y + h * 0.36f, x + w * 0.7f, y + h * 0.45f);
            p.quadraticTo (x + w * 0.95f, y + h * 0.45f, x + w * 0.92f, y + h * 0.05f);
            p.quadraticTo (x + w * 1.05f, y + h * 0.6f, x + w * 0.82f, y + h * 0.7f);
            p.quadraticTo (cx, y + h * 1.12f, x + w * 0.18f, y + h * 0.7f);
            p.quadraticTo (x - w * 0.05f, y + h * 0.6f, x + w * 0.08f, y + h * 0.05f);
            p.closeSubPath();
            g.fillPath (p);
            break;
        case fxDoubler:
            for (float s : { 0.35f, 0.65f })
                g.drawEllipse (R (w * 0.56f, w * 0.56f).withCentre ({ x + w * s, cy }), w * 0.11f);
            break;
        case fxPhone:
            p.addRoundedRectangle (x + w * 0.24f, y + h * 0.03f, w * 0.52f, h * 0.94f, w * 0.12f);
            stroke (g, p, w * 0.1f);
            g.fillRoundedRectangle (cx - w * 0.1f, y + h * 0.17f, w * 0.2f, h * 0.07f, h * 0.03f);
            g.fillEllipse (R (w * 0.13f, w * 0.13f).withCentre ({ cx, y + h * 0.8f }));
            break;
        default: break;
    }
}

void drawToolIcon (juce::Graphics& g, Tool t, R a, juce::Colour c)
{
    g.setColour (c);
    const float x = a.getX(), y = a.getY(), w = a.getWidth(), h = a.getHeight();
    juce::Path p;
    switch (t)
    {
        case Tool::pencil:
            p.addRectangle (-w * 0.12f, -h * 0.5f, w * 0.24f, h * 0.72f);
            p.addTriangle (-w * 0.12f, h * 0.27f, w * 0.12f, h * 0.27f, 0, h * 0.5f);
            p.applyTransform (juce::AffineTransform::rotation (pi * 0.25f).translated (a.getCentre()));
            g.fillPath (p);
            break;
        case Tool::eraser:
            p.addRoundedRectangle (-w * 0.44f, -h * 0.24f, w * 0.88f, h * 0.48f, w * 0.1f);
            p.applyTransform (juce::AffineTransform::rotation (-pi * 0.25f).translated (a.getCentre()));
            stroke (g, p, 1.6f);
            p.clear();
            p.addRoundedRectangle (-w * 0.44f, -h * 0.24f, w * 0.44f, h * 0.48f, w * 0.1f);
            p.applyTransform (juce::AffineTransform::rotation (-pi * 0.25f).translated (a.getCentre()));
            g.fillPath (p);
            break;
        case Tool::scissors:
            p.startNewSubPath (x + w * 0.3f, y + h * 0.66f);  p.lineTo (x + w * 0.82f, y + h * 0.04f);
            p.startNewSubPath (x + w * 0.7f, y + h * 0.66f);  p.lineTo (x + w * 0.18f, y + h * 0.04f);
            p.addEllipse (x + w * 0.06f, y + h * 0.64f, w * 0.3f, h * 0.3f);
            p.addEllipse (x + w * 0.64f, y + h * 0.64f, w * 0.3f, h * 0.3f);
            stroke (g, p, 1.7f);
            break;
        case Tool::dropper:
            p.addRoundedRectangle (-w * 0.16f, -h * 0.55f, w * 0.32f, h * 0.36f, w * 0.12f);
            p.addRectangle (-w * 0.26f, -h * 0.2f, w * 0.52f, h * 0.1f);
            p.addRoundedRectangle (-w * 0.1f, -h * 0.1f, w * 0.2f, h * 0.5f, w * 0.06f);
            p.applyTransform (juce::AffineTransform::rotation (pi * 0.25f).translated (a.getCentre()));
            g.fillPath (p);
            break;
    }
}

void drawIcon (juce::Graphics& g, Icon i, R a, juce::Colour c)
{
    g.setColour (c);
    const float x = a.getX(), y = a.getY(), w = a.getWidth(), h = a.getHeight(), cx = a.getCentreX(), cy = a.getCentreY();
    juce::Path p;
    switch (i)
    {
        case Icon::clear:
            p.startNewSubPath (x + w * 0.15f, y + h * 0.15f); p.lineTo (x + w * 0.85f, y + h * 0.85f);
            p.startNewSubPath (x + w * 0.85f, y + h * 0.15f); p.lineTo (x + w * 0.15f, y + h * 0.85f);
            stroke (g, p, 1.8f);
            break;
        case Icon::undo:
        case Icon::redo:
            p.startNewSubPath (x + w * 0.1f, y + h * 0.36f);
            p.lineTo (x + w * 0.58f, y + h * 0.36f);
            p.cubicTo (x + w * 1.0f, y + h * 0.36f, x + w * 1.0f, y + h * 0.88f, x + w * 0.58f, y + h * 0.88f);
            p.lineTo (x + w * 0.4f, y + h * 0.88f);
            p.startNewSubPath (x + w * 0.36f, y + h * 0.08f);
            p.lineTo (x + w * 0.08f, y + h * 0.36f);
            p.lineTo (x + w * 0.36f, y + h * 0.64f);
            if (i == Icon::redo)
                p.applyTransform (juce::AffineTransform::scale (-1.0f, 1.0f, cx, cy));
            stroke (g, p, 1.8f);
            break;
        case Icon::play:
            p.addTriangle (x + w * 0.18f, y + h * 0.06f, x + w * 0.18f, y + h * 0.94f, x + w * 0.92f, cy);
            g.fillPath (p);
            break;
        case Icon::stop:
            g.fillRoundedRectangle (a.reduced (w * 0.12f), 2.0f);
            break;
        case Icon::loop:
            p.addRoundedRectangle (x, y + h * 0.2f, w, h * 0.6f, h * 0.3f);
            stroke (g, p, 1.7f);
            p.clear();
            p.addTriangle (cx - w * 0.12f, y - h * 0.02f, cx - w * 0.12f, y + h * 0.42f, cx + w * 0.22f, y + h * 0.2f);
            g.fillPath (p);
            break;
        case Icon::drag:
            for (int r = 0; r < 3; ++r)
                for (int q = 0; q < 2; ++q)
                    g.fillEllipse (R (3.0f, 3.0f).withCentre ({ x + w * (0.3f + 0.4f * (float) q), y + h * (0.15f + 0.35f * (float) r) }));
            break;
        case Icon::magnet:
            p.startNewSubPath (x + w * 0.18f, y + h * 0.08f);
            p.lineTo (x + w * 0.18f, y + h * 0.5f);
            p.cubicTo (x + w * 0.18f, y + h * 1.02f, x + w * 0.82f, y + h * 1.02f, x + w * 0.82f, y + h * 0.5f);
            p.lineTo (x + w * 0.82f, y + h * 0.08f);
            g.strokePath (p, juce::PathStrokeType (w * 0.26f));
            break;
        case Icon::shape:
            p.startNewSubPath (x, y + h * 0.85f);
            p.cubicTo (x + w * 0.45f, y + h * 0.85f, x + w * 0.4f, y + h * 0.15f, x + w, y + h * 0.15f);
            stroke (g, p, 1.8f);
            break;
        case Icon::dice:
            g.drawRoundedRectangle (a.reduced (0.8f), w * 0.22f, 1.7f);
        {
            const juce::Point<float> pips[] = { { 0.3f, 0.3f }, { 0.7f, 0.7f }, { 0.5f, 0.5f }, { 0.7f, 0.3f }, { 0.3f, 0.7f } };
            for (auto q : pips)
                g.fillEllipse (R (w * 0.17f, w * 0.17f).withCentre ({ x + w * q.x, y + h * q.y }));
            break;
        }
        case Icon::mic:
            g.fillRoundedRectangle (cx - w * 0.18f, y, w * 0.36f, h * 0.6f, w * 0.18f);
            p.addCentredArc (cx, y + h * 0.42f, w * 0.34f, h * 0.36f, 0, pi * 0.5f, pi * 1.5f, true);
            p.startNewSubPath (cx, y + h * 0.78f); p.lineTo (cx, y + h);
            stroke (g, p, 1.6f);
            break;
        case Icon::dots:
            for (float s : { 0.15f, 0.5f, 0.85f })
                g.fillEllipse (R (3.6f, 3.6f).withCentre ({ x + w * s, cy }));
            break;
        case Icon::none: break;
    }
}

//==============================================================================
void Btn::refresh()
{
    const bool on = isOn != nullptr && isOn();
    const bool av = isAvailable == nullptr || isAvailable();
    if (on != wasOn || av != wasAvailable)
    {
        wasOn = on;
        wasAvailable = av;
        repaint();
    }
}

float Btn::idealWidth() const
{
    const float tw = text.isEmpty() ? 0.0f : juce::GlyphArrangement::getStringWidth (ctx.lf.makeFont (style == flat ? 11.0f : 12.0f, false, 0.06f), text) + 2.0f;
    const float iw = icon == Icon::none ? 0.0f : (style == flat ? 12.0f : 14.0f);
    return tw + iw + (tw > 0 && iw > 0 ? 6.0f : 0.0f) + (style == flat ? 14.0f : 28.0f);
}

void Btn::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (1.0f);
    const float corner = style == flat ? 7.0f : b.getHeight() * 0.5f;
    const bool over = isMouseOver() && wasAvailable;
    juce::Colour fg;

    if (style == flat)
    {
        fg = Palette::white;
        if (wasOn)       { g.setColour (Palette::mainPurple); g.fillRoundedRectangle (b, corner); }
        else if (over)   { g.setColour (Palette::white.withAlpha (0.12f)); g.fillRoundedRectangle (b, corner); }
    }
    else if (style == pill)
    {
        fg = Palette::white;
        g.setColour (over ? Palette::neonPurple : Palette::mainPurple);
        g.fillRoundedRectangle (b, corner);
    }
    else
    {
        fg = wasOn ? Palette::white : Palette::darkPurple;
        g.setColour (wasOn ? Palette::mainPurple : Palette::white.withAlpha (over ? 1.0f : 0.75f));
        g.fillRoundedRectangle (b, corner);
        g.setColour (Palette::mainPurple.withAlpha (0.35f));
        g.drawRoundedRectangle (b, corner, 1.0f);
    }

    fg = fg.withMultipliedAlpha (wasAvailable ? 1.0f : Palette::disabledAlphaVal);
    const auto font = ctx.lf.makeFont (text.length() == 1 ? 18.0f : style == flat ? 11.0f : 12.0f, false, 0.06f);
    const float tw = text.isEmpty() ? 0.0f : juce::GlyphArrangement::getStringWidth (font, text) + 2.0f;
    const float is = icon == Icon::none ? 0.0f : (style == flat ? 12.0f : 14.0f);
    const float gap = tw > 0 && is > 0 ? 6.0f : 0.0f;
    float x = b.getCentreX() - (tw + is + gap) * 0.5f;
    if (is > 0)
        drawIcon (g, icon, { x, b.getCentreY() - is * 0.5f, is, is }, fg);
    if (tw > 0)
    {
        g.setColour (fg);
        g.setFont (font);
        g.drawText (text, R (x + is + gap, b.getY(), tw + 4.0f, b.getHeight()), juce::Justification::centredLeft, false);
    }
}

void Btn::mouseUp (const juce::MouseEvent& e)
{
    repaint();
    if (! wasAvailable || dragged || ! getLocalBounds().contains (e.getPosition()))
        return;
    if (e.mods.isPopupMenu() && onRightClick != nullptr)
        onRightClick();
    else if (onClick != nullptr)
        onClick();
    refresh();
}

void Btn::mouseDrag (const juce::MouseEvent& e)
{
    if (onDragOut != nullptr && wasAvailable && ! dragged && e.getDistanceFromDragStart() > 6)
    {
        dragged = true;
        onDragOut();
    }
}

//==============================================================================
ValueControl::ValueControl (Ctx c, bool isBig) : ctx (c), big (isBig)
{
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    addAndMakeVisible (label);
    label.setJustificationType (juce::Justification::centred);
    label.setEditable (true, false, false);
    label.setMouseCursor (juce::MouseCursor::IBeamCursor);
    label.setMinimumHorizontalScale (0.7f);
    label.onEditorShow = [this]
    {
        if (auto* ed = label.getCurrentTextEditor())
        {
            ed->setJustification (juce::Justification::centred);
            ed->selectAll();
        }
    };
    label.onTextChange = [this]
    {
        const auto t = label.getText().trim();
        float v = t.replaceCharacter (',', '.').retainCharacters ("0123456789.-").getFloatValue();
        if (! lengths.empty())
        {
            int found = -1;
            for (size_t i = 0; i < lengths.size(); ++i)
                if (t.equalsIgnoreCase (lengths[i].name))
                    found = (int) i;
            v = found >= 0 ? (float) found : (get != nullptr ? get() : 0.0f);
        }
        else if (info.kind == ParamInfo::kiloHertz && v < 100.0f)
            v *= 1000.0f;
        else if (info.kind == ParamInfo::repeats && t.equalsIgnoreCase ("all"))
            v = info.max;
        if (t.isNotEmpty())
        {
            if (begin != nullptr) begin();
            apply (v);
            if (end != nullptr) end();
        }
        shown = -1.0e9f;
        refresh();
    };
}

float ValueControl::toNorm (float v) const
{
    const float n = (v - lo()) / juce::jmax (1.0e-6f, hi() - lo());
    if (! lengths.empty() || info.skewMid <= 0.0f)
        return juce::jlimit (0.0f, 1.0f, n);
    const float skew = std::log (0.5f) / std::log ((info.skewMid - lo()) / (hi() - lo()));
    return std::pow (juce::jlimit (0.0f, 1.0f, n), skew);
}

float ValueControl::fromNorm (float n) const
{
    if (lengths.empty() && info.skewMid > 0.0f)
    {
        const float skew = std::log (0.5f) / std::log ((info.skewMid - lo()) / (hi() - lo()));
        n = std::pow (n, 1.0f / skew);
    }
    return lo() + n * (hi() - lo());
}

void ValueControl::apply (float v)
{
    v = juce::jlimit (lo(), hi(), v);
    if (! lengths.empty() || info.kind == ParamInfo::repeats || info.kind == ParamInfo::semitones || info.kind == ParamInfo::percent)
        v = std::round (v);
    if (set != nullptr)
        set (v);
    refresh();
}

juce::String ValueControl::valueText() const
{
    const float v = get != nullptr ? get() : 0.0f;
    if (! lengths.empty())
        return lengths[(size_t) juce::jlimit (0, (int) lengths.size() - 1, juce::roundToInt (v))].name;
    return formatParam (info, v);
}

void ValueControl::refresh()
{
    if (get == nullptr)
        return;
    const float v = get();
    if (! juce::exactlyEqual (v, shown))
    {
        shown = v;
        if (! label.isBeingEdited())
            label.setText (valueText(), juce::dontSendNotification);
        repaint();
    }
    label.setColour (juce::Label::textColourId, onDark ? Palette::white : Palette::darkPurple);
}

void ValueControl::step (int d)
{
    if (get == nullptr)
        return;
    if (begin != nullptr) begin();
    const float unit = ! lengths.empty() || info.kind == ParamInfo::semitones || info.kind == ParamInfo::repeats ? 1.0f : (hi() - lo()) / 30.0f;
    apply (get() + unit * (float) d);
    if (end != nullptr) end();
}

juce::Rectangle<float> ValueControl::dialArea() const
{
    auto b = getLocalBounds().toFloat();
    if (big)
    {
        const float s = juce::jmin (b.getWidth(), b.getHeight());
        return b.withSizeKeepingCentre (s, s).reduced (16.0f);
    }
    return b.removeFromTop (juce::jmin (b.getWidth(), b.getHeight() - 32.0f)).withSizeKeepingCentre (50.0f, 50.0f);
}

void ValueControl::resized()
{
    if (compact)
    {
        label.setFont (ctx.lf.makeFont (13.0f));
        label.setBounds (getLocalBounds().withTrimmedLeft (36).reduced (2, 6));
        return;
    }
    if (big)
    {
        label.setFont (ctx.lf.makeFont (40.0f));
        label.setBounds (getLocalBounds().withSizeKeepingCentre (170, 50).translated (0, -6));
    }
    else
    {
        label.setFont (ctx.lf.makeFont (13.5f));
        label.setBounds (getLocalBounds().removeFromBottom (20));
    }
}

void ValueControl::paint (juce::Graphics& g)
{
    if (compact)
    {
        const auto b = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (Palette::white.withAlpha (0.75f));
        g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
        g.setColour (Palette::mainPurple.withAlpha (0.35f));
        g.drawRoundedRectangle (b, b.getHeight() * 0.5f, 1.0f);
        g.setColour (Palette::mainPurple);
        g.setFont (ctx.lf.makeFont (10.0f, false, 0.06f));
        g.drawText (info.name, b.withTrimmedLeft (12).withWidth (32), juce::Justification::centredLeft, false);
        return;
    }
    const auto a = dialArea();
    const auto c = a.getCentre();
    const float r = a.getWidth() * 0.5f - (big ? 6.0f : 2.0f);
    const float a0 = -pi * 0.75f, a1 = pi * 0.75f;
    const float n = toNorm (get != nullptr ? get() : 0.0f);
    const float ang = a0 + (a1 - a0) * n;
    const float w = big ? 13.0f : 3.4f;
    const bool bipolar = lengths.empty() && info.min < 0.0f && info.max > 0.0f && info.kind == ParamInfo::decibels;
    const float from = bipolar ? a0 + (a1 - a0) * toNorm (0.0f) : a0;
    const auto fg = onDark ? Palette::white : Palette::darkPurple;
    const auto bright = tone.interpolatedWith (Palette::white, onDark ? 0.15f : 0.0f);

    juce::Path track, val;
    track.addCentredArc (c.x, c.y, r, r, 0, a0, a1, true);
    g.setColour (big ? Palette::canvas : fg.withAlpha (0.16f));
    stroke (g, track, w);

    if (std::abs (ang - from) > 0.01f)
    {
        val.addCentredArc (c.x, c.y, r, r, 0, juce::jmin (from, ang), juce::jmax (from, ang), true);
        if (big)
        {
            g.setColour (Palette::neonPurple.withAlpha (0.16f));
            stroke (g, val, w + 12.0f);
            g.setColour (Palette::neonPurple.withAlpha (0.22f));
            stroke (g, val, w + 5.0f);
        }
        g.setColour (big ? bright.interpolatedWith (Palette::neonPurple, 0.35f) : (onDark ? Palette::neonPurple : Palette::mainPurple));
        stroke (g, val, w);
    }

    const auto dot = juce::Point<float> (c.x + std::sin (ang) * r, c.y - std::cos (ang) * r);
    if (big)
    {
        g.setColour (Palette::white);
        g.fillEllipse (R (20.0f, 20.0f).withCentre (dot));
        g.setColour (Palette::white.withAlpha (0.6f));
        g.setFont (ctx.lf.makeFont (11.0f, false, 0.12f));
        g.drawText (info.name, R (160, 16).withCentre ({ c.x, c.y + 27.0f }), juce::Justification::centred, false);

        const juce::String mn = lengths.empty() ? formatParam (info, info.min) : juce::String (lengths.front().name);
        const juce::String mx = lengths.empty() ? formatParam (info, info.max) : juce::String (lengths.back().name);
        g.setFont (ctx.lf.makeFont (11.0f));
        const float ly = a.getBottom() - 6.0f;
        g.drawText (mn, R (60, 14).withCentre ({ a.getX() + 6.0f, ly }), juce::Justification::centred, false);
        g.drawText (mx, R (60, 14).withCentre ({ a.getRight() - 6.0f, ly }), juce::Justification::centred, false);
    }
    else
    {
        const float br = r - 6.0f;
        juce::ColourGradient grad (Palette::mainPurple.interpolatedWith (Palette::darkPurple, 0.45f), c.x - br * 0.3f, c.y - br * 0.5f,
                                   Palette::darkPurple, c.x + br * 0.5f, c.y + br * 0.8f, true);
        g.setGradientFill (grad);
        g.fillEllipse (R (br * 2, br * 2).withCentre (c));
        g.setColour (Palette::white.withAlpha (0.22f));
        g.drawEllipse (R (br * 2, br * 2).withCentre (c), 1.0f);
        g.setColour (Palette::white);
        g.fillEllipse (R (4.4f, 4.4f).withCentre ({ c.x + std::sin (ang) * br * 0.62f, c.y - std::cos (ang) * br * 0.62f }));

        g.setColour (fg.withAlpha (0.65f));
        g.setFont (ctx.lf.makeFont (9.5f, false, 0.06f));
        g.drawText (info.name, getLocalBounds().toFloat().removeFromBottom (33.0f).removeFromTop (13.0f), juce::Justification::centred, false);
    }
}

void ValueControl::mouseDown (const juce::MouseEvent& e)
{
    dragNorm = toNorm (get != nullptr ? get() : 0.0f);
    lastY = e.position.y - e.position.x;
    dragging = false;
}

void ValueControl::mouseDrag (const juce::MouseEvent& e)
{
    if (get == nullptr || e.mods.isPopupMenu())
        return;
    if (! dragging)
    {
        dragging = true;
        if (begin != nullptr) begin();
    }
    const float y = e.position.y - e.position.x;      // arriba o a la derecha = mas
    dragNorm = juce::jlimit (0.0f, 1.0f, dragNorm + (lastY - y) / (e.mods.isShiftDown() ? 1400.0f : 190.0f));
    lastY = y;
    apply (fromNorm (dragNorm));
}

void ValueControl::mouseUp (const juce::MouseEvent&)
{
    if (dragging && end != nullptr)
        end();
    dragging = false;
}

void ValueControl::mouseDoubleClick (const juce::MouseEvent&)
{
    if (begin != nullptr) begin();
    apply (info.def);
    if (end != nullptr) end();
}

void ValueControl::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    if (std::abs (w.deltaY) > 0.01f)
        step (w.deltaY > 0 ? 1 : -1);
}

//==============================================================================
void Segments::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour (Palette::canvas);
    g.fillRoundedRectangle (b, 9.0f);
    shown = get != nullptr ? get() : 0;
    const float w = (b.getWidth() - 6.0f) / (float) juce::jmax (1, items.size());
    g.setFont (ctx.lf.makeFont (11.0f, false, 0.05f));
    for (int i = 0; i < items.size(); ++i)
    {
        const R s (b.getX() + 3.0f + w * (float) i, b.getY() + 3.0f, w, b.getHeight() - 6.0f);
        if (i == shown)
        {
            g.setColour (Palette::mainPurple);
            g.fillRoundedRectangle (s, 7.0f);
        }
        g.setColour (Palette::white.withAlpha (i == shown ? 1.0f : 0.6f));
        g.drawText (items[i], s, juce::Justification::centred, false);
    }
}

void Segments::mouseDown (const juce::MouseEvent& e)
{
    const int i = juce::jlimit (0, juce::jmax (0, items.size() - 1), (int) ((e.position.x - 3.0f) / ((float) getWidth() - 6.0f) * (float) items.size()));
    if (set != nullptr)
        set (i);
    repaint();
}
} // namespace jeyb
