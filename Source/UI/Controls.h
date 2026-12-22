#pragma once

#include "../PluginProcessor.h"
#include "JeyBLookAndFeel.h"
#include "Palette.h"

namespace jeyb
{
struct Ctx
{
    EffectsRandomProcessor& p;
    JeyBLookAndFeel& lf;
};

//== Iconos ====================================================================
void drawFxIcon (juce::Graphics&, int fx, juce::Rectangle<float>, juce::Colour);
void drawToolIcon (juce::Graphics&, Tool, juce::Rectangle<float>, juce::Colour);

enum class Icon { none, clear, undo, redo, play, stop, loop, drag, magnet, shape, dice, mic, dots };
void drawIcon (juce::Graphics&, Icon, juce::Rectangle<float>, juce::Colour);

//== Boton con icono y texto ===================================================
class Btn : public juce::Component, public juce::SettableTooltipClient
{
public:
    enum Style { flat, pill, light };

    Btn (Ctx c, juce::String t, Icon i, Style s) : ctx (c), text (std::move (t)), icon (i), style (s)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    std::function<void()> onClick, onRightClick, onDragOut;
    std::function<bool()> isOn;
    std::function<bool()> isAvailable;

    void setText (const juce::String& t, Icon i)
    {
        if (t != text || i != icon) { text = t; icon = i; repaint(); }
    }
    void refresh();
    float idealWidth() const;

    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override  { repaint(); }
    void mouseExit (const juce::MouseEvent&) override   { repaint(); }
    void mouseDown (const juce::MouseEvent&) override   { dragged = false; repaint(); }
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

private:
    Ctx ctx;
    juce::String text;
    Icon icon;
    Style style;
    bool wasOn = false, wasAvailable = true, dragged = false;
};

//== Control de valor: base de los mandos y del dial ===========================
class ValueControl : public juce::Component
{
public:
    ValueControl (Ctx, bool big);

    ParamInfo info { "", 0, 1, 0, ParamInfo::none, 0 };
    std::vector<LengthOption> lengths;      // si hay, el valor es un indice
    std::function<float()> get;
    std::function<void (float)> set;
    std::function<void()> begin, end;
    juce::Colour tone { Palette::neonPurple };
    bool onDark = true;
    bool compact = false;       // capsula sin mando, para la cabecera

    void refresh();
    void step (int direction);
    juce::String valueText() const;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    float lo() const { return lengths.empty() ? info.min : 0.0f; }
    float hi() const { return lengths.empty() ? info.max : (float) lengths.size() - 1.0f; }
    float toNorm (float v) const;
    float fromNorm (float n) const;
    void apply (float v);
    juce::Rectangle<float> dialArea() const;

    Ctx ctx;
    bool big;
    juce::Label label;
    float dragNorm = 0, lastY = 0, shown = -1.0e9f;
    bool dragging = false;
};

//== Selector segmentado =======================================================
class Segments : public juce::Component
{
public:
    explicit Segments (Ctx c) : ctx (c) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    juce::StringArray items;
    std::function<int()> get;
    std::function<void (int)> set;

    void refresh() { if (get != nullptr && get() != shown) repaint(); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    Ctx ctx;
    int shown = -1;
};
} // namespace jeyb
