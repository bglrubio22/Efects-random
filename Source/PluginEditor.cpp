#include "PluginEditor.h"

namespace jeyb
{
using R = juce::Rectangle<float>;

class ToolButton : public juce::Component, public juce::SettableTooltipClient
{
public:
    ToolButton (Ctx c, Tool t, const juce::String& tip) : ctx (c), tool (t)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setTooltip (tip);
    }
    void paint (juce::Graphics& g) override
    {
        const bool on = ctx.p.ui.tool == tool;
        const auto b = getLocalBounds().toFloat().reduced (1.5f);
        g.setColour (on ? Palette::mainPurple : Palette::white.withAlpha (isMouseOver() ? 0.16f : 0.06f));
        g.fillRoundedRectangle (b, 8.0f);
        g.setColour (on ? Palette::neonPurple : Palette::white.withAlpha (0.35f));
        g.drawRoundedRectangle (b, 8.0f, 1.4f);
        drawToolIcon (g, tool, b.withSizeKeepingCentre (15, 15), Palette::white);
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }
    void mouseDown (const juce::MouseEvent&) override
    {
        ctx.p.ui.tool = tool;
        ctx.p.ui.copied = false;
        if (auto* parent = getParentComponent())
            parent->repaint();
    }

private:
    Ctx ctx;
    Tool tool;
};

//==============================================================================
FxCard::FxCard (Ctx c, int f) : ctx (c), fx (f), mix (c, false)
{
    addAndMakeVisible (mix);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    mix.info = { "MIX", 0, 100, fxInfo (fx).defaultMix, ParamInfo::percent, 0 };
    mix.tone = Palette::fx (fx);
    auto* prm = ctx.p.mixParam (fx);
    mix.get = [prm] { return prm->convertFrom0to1 (prm->getValue()); };
    mix.set = [prm] (float v) { prm->setValueNotifyingHost (prm->convertTo0to1 (v)); };
    mix.begin = [prm] { prm->beginChangeGesture(); };
    mix.end = [prm] { prm->endChangeGesture(); };
}

void FxCard::resized() { mix.setBounds (getLocalBounds().withTrimmedTop (54).reduced (8, 0).withTrimmedBottom (8)); }

void FxCard::refresh()
{
    mix.refresh();
    const int s = ctx.p.doc().count (fx) * 4 + (ctx.p.ui.fx == fx ? 2 : 0) + (ctx.p.onParam (fx)->getValue() > 0.5f ? 1 : 0);
    if (s != shownState)
    {
        shownState = s;
        mix.setAlpha (ctx.p.doc().count (fx) > 0 || ctx.p.ui.fx == fx ? 1.0f : 0.6f);
        repaint();
    }
}

void FxCard::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (3.0f);
    const bool sel = ctx.p.ui.fx == fx;
    const int n = ctx.p.doc().count (fx);
    const bool on = ctx.p.onParam (fx)->getValue() > 0.5f;

    if (sel)
    {
        g.setColour (Palette::neonPurple.withAlpha (0.35f));
        g.fillRoundedRectangle (b.expanded (3.0f), 14.0f);
    }
    g.setColour (Palette::nightPurple.interpolatedWith (Palette::darkPurple, isMouseOver (true) || sel ? 0.7f : 0.0f));
    g.fillRoundedRectangle (b, 12.0f);
    g.setColour (sel ? Palette::neonPurple : Palette::white.withAlpha (0.12f));
    g.drawRoundedRectangle (b, 12.0f, sel ? 2.2f : 1.0f);

    const float a = n > 0 || sel ? 1.0f : 0.6f;
    g.setColour (Palette::white.withAlpha (a));
    g.setFont (ctx.lf.makeFont (12.5f, false, 0.03f));
    g.drawText (fxInfo (fx).name, R (b.getX() + 10, b.getY() + 10, 80, 15), juce::Justification::centredLeft, false);
    g.setColour (Palette::white.withAlpha (0.6f * a));
    g.setFont (ctx.lf.makeFont (10.0f, false, 0.04f));
    g.drawText (n == 0 || ! on ? juce::String ("OFF") : juce::String (n) + (n == 1 ? " AREA" : " AREAS"),
                R (b.getX() + 10, b.getY() + 27, 80, 12), juce::Justification::centredLeft, false);

    const auto badge = R (26, 26).withPosition (b.getRight() - 34, b.getY() + 9);
    g.setColour (n > 0 && on ? Palette::fx (fx) : Palette::white.withAlpha (0.08f));
    g.fillRoundedRectangle (badge, 8.0f);
    if (fx == fxDemon && n > 0 && on)
    {
        g.setColour (Palette::neonPurple);
        g.drawRoundedRectangle (badge, 8.0f, 1.4f);
    }
    const bool lightTone = fx == fxStutter || fx == fxPhone || fx == fxDoubler;
    drawFxIcon (g, fx, badge.reduced (6), n > 0 && on && lightTone ? Palette::darkPurple : Palette::white.withAlpha (a));
}

void FxCard::mouseDown (const juce::MouseEvent&)
{
    auto& u = ctx.p.ui;
    u.fx = fx;
    u.zone = 0;
    u.tool = Tool::pencil;
    ctx.p.edit ([] (Document&) {});
    if (auto* parent = getParentComponent())
        parent->repaint();
}

//==============================================================================
EditPanel::EditPanel (Ctx c)
    : ctx (c), tabs (c), modes (c), exportSeg (c),
      solo (c, "WET SOLO", Icon::none, Btn::flat), minus (c, "-", Icon::none, Btn::flat), plus (c, "+", Icon::none, Btn::flat),
      dial (c, true), k1 (c, false), k2 (c, false), k3 (c, false)
{
    for (auto* x : std::initializer_list<juce::Component*> { &tabs, &modes, &exportSeg, &solo, &dial, &minus, &plus, &k1, &k2, &k3 })
        addChildComponent (x);
    tabs.setVisible (true);
    solo.setVisible (true);

    tabs.items = { "PRESETS", "EDIT", "MORE" };
    tabs.get = [this] { return ctx.p.ui.tab; };
    tabs.set = [this] (int i) { ctx.p.ui.tab = i; refresh(); };

    solo.isOn = [this] { return ctx.p.wetSolo.load(); };
    solo.onClick = [this] { ctx.p.wetSolo = ! ctx.p.wetSolo.load(); };
    solo.setTooltip (utf8 ("Escuchar solo los efectos"));

    minus.onClick = [this] { dial.step (-1); };
    plus.onClick = [this] { dial.step (1); };

    exportSeg.items = { "FULL", "WET", "ZONE" };
    exportSeg.get = [this] { return (int) ctx.p.exportMode; };
    exportSeg.set = [this] (int i) { ctx.p.exportMode = (ExportMode) i; repaint(); };

    for (auto& e : extras)
    {
        e = std::make_unique<ValueControl> (ctx, false);
        addChildComponent (*e);
    }
    for (int i = 0; i < 5; ++i)
    {
        auto* b = presets.add (new Btn (ctx, {}, Icon::none, Btn::flat));
        addChildComponent (b);
    }
}

bool EditPanel::editingZone() const
{
    const auto* z = ctx.p.doc().find (ctx.p.ui.zone);
    return z != nullptr && z->fx == ctx.p.ui.fx;
}

const FxSettings& EditPanel::current() const
{
    return editingZone() ? ctx.p.doc().find (ctx.p.ui.zone)->s : ctx.p.doc().defaults[(size_t) ctx.p.ui.fx];
}

void EditPanel::change (const std::function<void (FxSettings&)>& f)
{
    const bool zone = editingZone();
    const int id = ctx.p.ui.zone, fx = ctx.p.ui.fx;
    ctx.p.edit ([&] (Document& d) { f (zone ? d.find (id)->s : d.defaults[(size_t) fx]); });
}

void EditPanel::rebuild()
{
    const auto& in = fxInfo (ctx.p.ui.fx);
    const auto tone = Palette::fx (ctx.p.ui.fx);

    modes.items.clear();
    for (auto* m : in.modes)
        modes.items.add (m);
    modes.get = [this] { return current().mode; };
    modes.set = [this] (int i) { ctx.p.beginEdit(); change ([i] (FxSettings& s) { s.mode = i; }); };

    auto bind = [this, tone] (ValueControl& c, const ParamInfo& info, float FxSettings::* field)
    {
        c.info = info;
        c.tone = tone;
        c.lengths.clear();
        c.get = [this, field] { return current().*field; };
        c.set = [this, field] (float v) { change ([field, v] (FxSettings& s) { s.*field = v; }); };
        c.begin = [this] { ctx.p.beginEdit(); };
        c.end = nullptr;
    };

    auto dialInfo = in.dial;
    if (! in.lengths.empty())
        dialInfo = { in.dialName, 0, (float) in.lengths.size() - 1, in.defaults.dial, ParamInfo::number, 0 };
    bind (dial, dialInfo, &FxSettings::dial);
    dial.lengths = in.lengths;

    bind (k1, in.k1, &FxSettings::k1);
    if (in.k2.kind != ParamInfo::none)
        bind (k2, in.k2, &FxSettings::k2);
    else
    {
        auto* prm = ctx.p.mixParam (ctx.p.ui.fx);
        k2.info = { "MIX", 0, 100, in.defaultMix, ParamInfo::percent, 0 };
        k2.tone = tone;
        k2.lengths.clear();
        k2.get = [prm] { return prm->convertFrom0to1 (prm->getValue()); };
        k2.set = [prm] (float v) { prm->setValueNotifyingHost (prm->convertTo0to1 (v)); };
        k2.begin = [prm] { prm->beginChangeGesture(); };
        k2.end = [prm] { prm->endChangeGesture(); };
    }
    bind (k3, { "LEVEL", -24, 12, 0, ParamInfo::decibels, 0 }, &FxSettings::level);

    float FxSettings::* fields[] = { &FxSettings::x1, &FxSettings::x2, &FxSettings::x3 };
    for (size_t i = 0; i < in.extras.size(); ++i)
        bind (*extras[i], in.extras[i], fields[i]);

    const auto& ps = fxPresets (ctx.p.ui.fx);
    for (int i = 0; i < presets.size(); ++i)
    {
        presets[i]->setText (ps[(size_t) i].name, Icon::none);
        presets[i]->isOn = [this, s = ps[(size_t) i].s] { return current() == s; };
        presets[i]->onClick = [this, s = ps[(size_t) i].s] { ctx.p.beginEdit(); change ([&s] (FxSettings& x) { x = s; }); };
    }
    layoutTab();
}

juce::Rectangle<int> EditPanel::body() const { return getLocalBounds().reduced (14).withTrimmedTop (94); }
R EditPanel::onSwitch() const                { return R (38, 20).withPosition ((float) getWidth() - 52, 62); }

void EditPanel::resized()
{
    tabs.setBounds (14, 14, getWidth() - 28, 34);
    solo.setBounds (getWidth() - 14 - 38 - 92, 60, 80, 24);
    layoutTab();
}

void EditPanel::layoutTab()
{
    const int tab = ctx.p.ui.tab;
    const auto& in = fxInfo (ctx.p.ui.fx);
    for (auto* x : std::initializer_list<juce::Component*> { &modes, &dial, &minus, &plus, &k1, &k2, &k3 })
        x->setVisible (tab == 1);
    exportSeg.setVisible (tab == 2);
    for (size_t i = 0; i < 3; ++i)
        extras[i]->setVisible (tab == 2 && i < in.extras.size());
    for (auto* b : presets)
        b->setVisible (tab == 0);

    auto b = body();
    if (tab == 1)
    {
        modes.setBounds (b.removeFromTop (34));
        b.removeFromTop (10);
        auto knobs = b.removeFromBottom (138);
        b.removeFromBottom (10);
        dial.setBounds (b.reduced (10, 8).withTrimmedBottom (14));
        const int cy = dial.getBottom() - 34;
        minus.setBounds (b.getCentreX() - 34, cy, 30, 26);
        plus.setBounds (b.getCentreX() + 4, cy, 30, 26);
        minus.toFront (false);
        plus.toFront (false);
        const int w = knobs.getWidth() / 3;
        k1.setBounds (knobs.removeFromLeft (w).reduced (4, 14));
        k2.setBounds (knobs.removeFromLeft (w).reduced (4, 14));
        k3.setBounds (knobs.reduced (4, 14));
    }
    else if (tab == 0)
    {
        for (auto* x : presets)
        {
            x->setBounds (b.removeFromTop (48));
            b.removeFromTop (8);
        }
    }
    else
    {
        b.removeFromTop (26);
        exportSeg.setBounds (b.removeFromTop (34));
        b.removeFromTop (110);
        auto row = b.removeFromTop (112);
        const int w = row.getWidth() / 3;
        for (auto& e : extras)
            e->setBounds (row.removeFromLeft (w).reduced (4, 0));
    }
}

void EditPanel::refresh()
{
    const int fx = ctx.p.ui.fx;
    const bool on = ctx.p.onParam (fx)->getValue() > 0.5f;
    if (fx != shownFx || ctx.p.ui.tab != shownTab)
    {
        shownFx = fx;
        shownTab = ctx.p.ui.tab;
        rebuild();
        repaint();
    }
    const int zone = editingZone() ? ctx.p.ui.zone : 0;
    if (zone != shownZone || on != shownOn)
    {
        shownZone = zone;
        shownOn = on;
        repaint();
    }
    tabs.refresh();
    modes.refresh();
    solo.refresh();
    for (auto* c : { &dial, &k1, &k2, &k3 })
        c->refresh();
    for (size_t i = 0; i < fxInfo (fx).extras.size(); ++i)
        extras[i]->refresh();
    for (auto* b : presets)
        b->refresh();
}

void EditPanel::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour (Palette::nightPurple);
    g.fillRoundedRectangle (b, 14.0f);
    g.setColour (Palette::neonPurple);
    g.fillRoundedRectangle (R (90, 3).withCentre ({ b.getCentreX(), 4.0f }), 1.5f);

    const int fx = ctx.p.ui.fx;
    drawFxIcon (g, fx, R (16, 16).withPosition (16, 64), Palette::neonPurple);
    g.setColour (Palette::white);
    g.setFont (ctx.lf.makeFont (16.0f, false, 0.03f));
    g.drawText (fxInfo (fx).name, R (40, 58, 120, 18), juce::Justification::centredLeft, false);
    g.setColour (Palette::white.withAlpha (0.55f));
    g.setFont (ctx.lf.makeFont (9.5f, false, 0.06f));
    g.drawText (editingZone() ? "EDITING: ZONE" : "EDITING: DEFAULT", R (40, 77, 130, 12), juce::Justification::centredLeft, false);

    const auto sw = onSwitch();
    g.setColour (shownOn ? Palette::mainPurple : Palette::white.withAlpha (0.15f));
    g.fillRoundedRectangle (sw, 10.0f);
    g.setColour (Palette::white);
    g.fillEllipse (R (14, 14).withCentre ({ shownOn ? sw.getRight() - 10 : sw.getX() + 10, sw.getCentreY() }));

    if (ctx.p.ui.tab == 1)
    {
        g.setColour (Palette::darkPurple.withAlpha (0.55f));
        auto area = body().toFloat().withTrimmedTop (44);
        auto knobs = area.removeFromBottom (138);
        area.removeFromBottom (10);
        g.fillRoundedRectangle (area, 12.0f);
        const float w = knobs.getWidth() / 3.0f;
        for (int i = 0; i < 3; ++i)
            g.fillRoundedRectangle (knobs.withX (knobs.getX() + w * (float) i).withWidth (w).reduced (3, 0), 12.0f);
        g.setColour (Palette::white.withAlpha (0.10f));
        g.fillRoundedRectangle (minus.getBounds().toFloat(), 7.0f);
        g.fillRoundedRectangle (plus.getBounds().toFloat(), 7.0f);
    }
    else if (ctx.p.ui.tab == 0)
    {
        g.setColour (Palette::darkPurple.withAlpha (0.55f));
        for (auto* x : presets)
            g.fillRoundedRectangle (x->getBounds().toFloat(), 8.0f);
    }
    else
    {
        const auto a = body().toFloat();
        g.setColour (Palette::white.withAlpha (0.65f));
        g.setFont (ctx.lf.makeFont (11.0f, false, 0.06f));
        g.drawText (utf8 ("QUÉ EXPORTA «TO DAW»"), a.withHeight (18), juce::Justification::centredLeft, false);
        const char* help[] = { "Toda la voz con los efectos.",
                               "Solo las palabras con efecto y sus colas, para ponerlas en otra pista.",
                               "Solo la zona elegida, con su entrada y su cola." };
        g.setFont (ctx.lf.makeFont (12.5f));
        g.drawFittedText (utf8 (help[(int) ctx.p.exportMode]), a.withTrimmedTop (68).withHeight (40).toNearestInt(), juce::Justification::topLeft, 2, 1.0f);
        if (! fxInfo (fx).extras.empty())
        {
            g.setFont (ctx.lf.makeFont (11.0f, false, 0.06f));
            g.drawText (juce::String (fxInfo (fx).name) + utf8 (": MÁS AJUSTES"), a.withTrimmedTop (138).withHeight (18), juce::Justification::centredLeft, false);
        }
    }
}

void EditPanel::mouseDown (const juce::MouseEvent& e)
{
    if (onSwitch().expanded (6).contains (e.position))
    {
        auto* prm = ctx.p.onParam (ctx.p.ui.fx);
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->getValue() > 0.5f ? 0.0f : 1.0f);
        prm->endChangeGesture();
        ++ctx.p.revision;
        refresh();
    }
}

//==============================================================================
MainView::MainView (EffectsRandomProcessor& proc, JeyBLookAndFeel& l)
    : p (proc), lf (l), ctx { proc, l }, canvas (ctx), panel (ctx),
      listen (ctx, "LISTEN", Icon::mic, Btn::pill), live (ctx, "LIVE", Icon::none, Btn::light),
      random (ctx, "RANDOM", Icon::dice, Btn::pill), menu (ctx, {}, Icon::dots, Btn::light),
      clear (ctx, "CLEAR", Icon::clear, Btn::flat), undo (ctx, {}, Icon::undo, Btn::flat), redo (ctx, {}, Icon::redo, Btn::flat),
      play (ctx, "PLAY", Icon::play, Btn::flat), loop (ctx, "LOOP", Icon::loop, Btn::flat), toDaw (ctx, "TO DAW", Icon::drag, Btn::flat),
      snap (ctx, "SNAP", Icon::magnet, Btn::flat), shape (ctx, "SHAPE", Icon::shape, Btn::flat),
      bpm (ctx, false), output (ctx, false)
{
    setWantsKeyboardFocus (true);
    addAndMakeVisible (canvas);
    addAndMakeVisible (panel);
    for (int i = 0; i < numFx; ++i)
        addAndMakeVisible (cards.add (new FxCard (ctx, i)));

    const std::pair<Tool, const char*> t[] = { { Tool::pencil, "Lápiz: dibuja el efecto sobre la palabra" }, { Tool::eraser, "Goma: borra zonas" },
                                               { Tool::scissors, "Tijeras: parte una zona en dos" }, { Tool::dropper, "Cuentagotas: copia y pega ajustes" } };
    for (auto& x : t)
        addAndMakeVisible (tools.add (new ToolButton (ctx, x.first, utf8 (x.second))));
    for (auto* b : { &listen, &live, &random, &menu, &clear, &undo, &redo, &play, &loop, &toDaw, &snap, &shape })
        addAndMakeVisible (b);

    auto hasAudio = [this] { return p.hasAudio(); };
    listen.onClick = [this] { listenClicked(); };
    listen.setTooltip (utf8 ("Captura la voz mientras suena el DAW"));
    live.isOn = [this] { return p.isLive(); };
    live.onClick = [this] { p.setLive (! p.isLive()); };
    live.setTooltip (utf8 ("Oír los efectos mientras suena el DAW"));
    random.onClick = [this] { p.randomise(); };
    random.onRightClick = [this] { randomMenu(); };
    random.isAvailable = hasAudio;
    random.setTooltip (utf8 ("Efectos al azar sobre las palabras. Clic derecho: opciones"));
    menu.onClick = [this] { mainMenu(); };

    clear.onClick = [this] { p.clearZones(); };
    clear.isAvailable = [this] { return ! p.doc().zones.empty(); };
    undo.onClick = [this] { p.undo(); };
    undo.isAvailable = [this] { return p.canUndo(); };
    undo.setTooltip ("Deshacer");
    redo.onClick = [this] { p.redo(); };
    redo.isAvailable = [this] { return p.canRedo(); };
    redo.setTooltip ("Rehacer");
    play.onClick = [this] { p.togglePreview(); };
    play.isOn = [this] { return p.isPreviewing(); };
    play.isAvailable = hasAudio;
    play.setTooltip (utf8 ("Escuchar el resultado sin el DAW"));
    loop.onClick = [this] { p.loopOn = ! p.loopOn.load(); };
    loop.isOn = [this] { return p.loopOn.load(); };
    loop.setTooltip (utf8 ("Repetir la zona elegida, o lo que se ve"));
    toDaw.onClick = [this] { saveAs(); };
    toDaw.onDragOut = [this] { dragOut(); };
    toDaw.isAvailable = hasAudio;
    toDaw.setTooltip (utf8 ("Arrástralo a la playlist. Clic: guardar como WAV"));
    snap.onClick = [this] { p.ui.snap = ! p.ui.snap; };
    snap.isOn = [this] { return p.ui.snap; };
    snap.onRightClick = [this] { snapMenu(); };
    snap.setTooltip (utf8 ("Ajustar a la rejilla. Clic derecho: elegir rejilla"));
    shape.onClick = [this] { p.ui.shape = ! p.ui.shape; ++p.revision; };
    shape.isOn = [this] { return p.ui.shape; };
    shape.setTooltip (utf8 ("Curva de intensidad de la zona. Doble clic: añadir o quitar puntos"));

    addAndMakeVisible (bpm);
    bpm.onDark = false;
    bpm.compact = true;
    bpm.info = { "BPM", 40, 240, 120, ParamInfo::number, 0 };
    bpm.get = [this] { return (float) (p.hasAudio() || p.timeline().bpmManual ? p.timeline().bpm : p.hostBpm()); };
    bpm.set = [this] (float v) { p.setManualBpm (std::round (v * 10.0f) / 10.0f); };

    addAndMakeVisible (output);
    output.onDark = false;
    output.compact = true;
    output.info = { "OUT", -24, 12, 0, ParamInfo::decibels, 0 };
    auto* out = p.apvts.getParameter ("output");
    output.get = [out] { return out->convertFrom0to1 (out->getValue()); };
    output.set = [out] (float v) { out->setValueNotifyingHost (out->convertTo0to1 (v)); };
    output.begin = [out] { out->beginChangeGesture(); };
    output.end = [out] { out->endChangeGesture(); };

    setSize (W, H);
    refresh();
    startTimerHz (30);
}

MainView::~MainView() { stopTimer(); }

void MainView::resized()
{
    int x = 262;
    auto place = [&x] (Btn& b, int y, int h, int gap) { const int w = (int) std::ceil (b.idealWidth()); b.setBounds (x, y, w, h); x += w + gap; };
    listen.setBounds (x, 13, 128, 36); x += 136;
    place (live, 13, 36, 8);
    place (random, 13, 36, 18);
    bpm.setBounds (x, 14, 100, 34);
    output.setBounds (1000, 14, 110, 34);
    menu.setBounds (1118, 14, 46, 34);

    for (int i = 0; i < tools.size(); ++i)
        tools[i]->setBounds (30 + i * 36, 77, 33, 33);

    x = 0;
    int total = 0;
    for (auto* b : { &clear, &undo, &redo, &play, &loop, &toDaw, &snap, &shape })
        total += (int) std::ceil (b->idealWidth()) + 4;
    x = 822 - total;
    for (auto* b : { &clear, &undo, &redo, &play, &loop, &toDaw, &snap, &shape })
        place (*b, 80, 27, 4);

    canvas.setBounds (30, 118, 792, 436);
    const int cw = 820 / numFx;
    for (int i = 0; i < numFx; ++i)
        cards[i]->setBounds (16 + i * cw + (i * 1), 574, cw + 1, 170);
    panel.setBounds (852, 66, 312, 678);
}

void MainView::refresh()
{
    canvas.refresh();
    panel.refresh();
    for (auto* c : cards)
        c->refresh();
    for (auto* b : { &live, &random, &clear, &undo, &redo, &play, &loop, &toDaw, &snap, &shape })
        b->refresh();
    bpm.refresh();
    output.refresh();

    const auto cs = p.captureState();
    const bool rec = cs == CaptureTimeline::armed || cs == CaptureTimeline::recording;
    listen.setText (rec ? "STOP" : "LISTEN", rec ? Icon::stop : Icon::mic);
    play.setText (p.isPreviewing() ? "STOP" : "PLAY", p.isPreviewing() ? Icon::stop : Icon::play);

    const auto now = juce::Time::getMillisecondCounter();
    const juce::String msg = now < p.ui.messageUntil ? p.ui.message : juce::String();
    if (msg != lastMessage)
    {
        lastMessage = msg;
        repaint (0, 0, W, 66);
    }
    if (lastManual != p.timeline().bpmManual)
    {
        lastManual = p.timeline().bpmManual;
        repaint (0, 0, W, 66);
    }
    for (int ch = 0; ch < 2; ++ch)
    {
        const float m = juce::jlimit (0.0f, 1.0f, juce::jmap (juce::Decibels::gainToDecibels (p.outLevel (ch), -60.0f), -60.0f, 6.0f, 0.0f, 1.0f));
        if (std::abs (m - lastMeter[ch]) > 0.004f)
        {
            lastMeter[ch] = m;
            repaint (876, 20, 120, 22);
        }
    }
}

void MainView::paint (juce::Graphics& g)
{
    g.setGradientFill ({ Palette::lavenderTop, 0, 0, Palette::lavenderBottom, 0, (float) H, false });
    g.fillAll();

    // Logotipo
    const R badge (18, 12, 40, 40);
    g.setColour (Palette::mainPurple);
    g.fillRoundedRectangle (badge, 11.0f);
    g.setColour (Palette::white);
    const float bars[] = { 0.35f, 0.8f, 0.5f, 1.0f, 0.28f, 0.65f };
    for (int i = 0; i < 6; ++i)
        g.fillRoundedRectangle (badge.getX() + 6.5f + (float) i * 4.7f, badge.getCentreY() - bars[i] * 12, 3.0f, bars[i] * 24, 1.5f);
    g.setColour (Palette::darkPurple);
    g.setFont (lf.makeFont (19.0f, true));
    g.drawText ("EFFECTS", R (67, 12, 190, 20), juce::Justification::centredLeft, false);
    const float w = juce::GlyphArrangement::getStringWidth (lf.makeFont (19.0f, true), "EFFECTS ");
    g.setColour (Palette::mainPurple);
    g.drawText ("RANDOM", R (67 + w, 12, 190, 20), juce::Justification::centredLeft, false);
    g.setColour (Palette::darkPurple.withAlpha (0.7f));
    g.setFont (lf.makeFont (11.0f, false, 0.08f));
    g.drawText ("by JeyB", R (68, 34, 100, 14), juce::Justification::centredLeft, false);

    // BPM: origen
    g.setFont (lf.makeFont (10.0f, false, 0.06f));
    g.drawText (p.timeline().bpmManual ? "MANUAL" : "HOST", R ((float) bpm.getRight() + 6, 25, 60, 14), juce::Justification::centredLeft, false);

    // Medidor de salida
    for (int ch = 0; ch < 2; ++ch)
    {
        const R bar (880, 25.0f + (float) ch * 8, 112, 4);
        g.setColour (Palette::darkPurple.withAlpha (0.16f));
        g.fillRoundedRectangle (bar, 2.5f);
        if (lastMeter[ch] > 0.01f)
        {
            g.setColour (Palette::mainPurple);
            g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * lastMeter[ch]), 2.5f);
        }
    }

    // Panel de la onda
    juce::Path card;
    card.addRoundedRectangle (R (16, 66, 820, 500), 14.0f);
    juce::DropShadow (Palette::cardShadow(), 12, { 0, 4 }).drawForPath (g, card);
    g.setColour (Palette::canvas);
    g.fillPath (card);

    if (lastMessage.isNotEmpty())
    {
        const auto f = lf.makeFont (12.0f);
        g.setColour (Palette::darkPurple);
        g.setFont (f);
        g.drawFittedText (lastMessage, juce::Rectangle<int> (bpm.getRight() + 58, 10, 876 - bpm.getRight() - 62, 42), juce::Justification::centred, 3, 0.85f);
    }
}

bool MainView::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey)
    {
        canvas.deleteSelected();
        return true;
    }
    if (k.getModifiers().isCommandDown() && (k.getKeyCode() == 'Z' || k.getKeyCode() == 'z'))
    {
        k.getModifiers().isShiftDown() ? p.redo() : p.undo();
        return true;
    }
    if (k.getModifiers().isCommandDown() && (k.getKeyCode() == 'Y' || k.getKeyCode() == 'y'))
    {
        p.redo();
        return true;
    }
    return false;       // el resto (espacio, etc.) es del DAW
}

void MainView::listenClicked()
{
    if (p.captureState() == CaptureTimeline::idle && ! p.doc().zones.empty() && ! p.ui.confirmListen)
    {
        p.ui.confirmListen = true;
        ++p.revision;
        return;
    }
    p.toggleListen();
}

void MainView::dragOut()
{
    if (p.exportMode == ExportMode::zone && p.ui.zone == 0)
    {
        p.say (utf8 ("Elige primero una zona, o cambia a FULL en MORE."));
        return;
    }
    const auto f = p.exportForDrag();
    if (! f.existsAsFile())
    {
        p.say (utf8 ("No he podido crear el archivo."));
        return;
    }
    juce::Component::SafePointer<MainView> safe (this);
    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this, [safe]
    {
        if (safe != nullptr)
            safe->p.exported();
    });
}

void MainView::saveAs()
{
    if (p.exportMode == ExportMode::zone && p.ui.zone == 0)
    {
        p.say (utf8 ("Elige primero una zona, o cambia a FULL en MORE."));
        return;
    }
    chooser = std::make_unique<juce::FileChooser> ("Guardar WAV", juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile (p.exportName()), "*.wav");
    juce::Component::SafePointer<MainView> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                          [safe] (const juce::FileChooser& c)
    {
        const auto f = c.getResult();
        if (safe == nullptr || f == juce::File())
            return;
        if (safe->p.exportTo (f.withFileExtension ("wav")))
            safe->p.exported();
        else
            safe->p.say (utf8 ("No he podido guardar el archivo."));
    });
}

void MainView::show (juce::PopupMenu& m, juce::Component& at, std::function<void (int)> f)
{
    m.setLookAndFeel (&lf);
    juce::Component::SafePointer<MainView> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (at), [safe, f] (int r) { if (safe != nullptr && r != 0) f (r); });
}

void MainView::snapMenu()
{
    juce::PopupMenu m;
    const char* names[] = { "1/4", "1/8", "1/16", "1/32", "Palabra" };
    for (int i = 0; i < 5; ++i)
        m.addItem (i + 1, names[i], true, p.ui.snapIndex == i);
    show (m, snap, [this] (int r) { p.ui.snapIndex = r - 1; p.ui.snap = true; });
}

void MainView::randomMenu()
{
    juce::PopupMenu m;
    const char* names[] = { "Poco", "Medio", "Mucho" };
    m.addSectionHeader ("CANTIDAD");
    for (int i = 0; i < 3; ++i)
        m.addItem (i + 1, names[i], true, p.randomOptions.amount == i);
    m.addSectionHeader ("EFECTOS");
    for (int i = 0; i < numFx; ++i)
        m.addItem (10 + i, fxInfo (i).name, true, p.randomOptions.allowed[(size_t) i]);
    show (m, random, [this] (int r)
    {
        if (r < 10) p.randomOptions.amount = r - 1;
        else        p.randomOptions.allowed[(size_t) r - 10] = ! p.randomOptions.allowed[(size_t) r - 10];
    });
}

void MainView::mainMenu()
{
    juce::PopupMenu m;
    m.addSectionHeader (utf8 ("TAMAÑO"));
    const int sizes[] = { 75, 100, 125, 150 };
    for (int s : sizes)
        m.addItem (s, juce::String (s) + "%");
    m.addSeparator();
    m.addItem (1, "Usar el BPM del DAW", p.timeline().bpmManual);
    m.addItem (2, "Ver toda la voz", p.hasAudio());
    m.addSeparator();
    m.addItem (3, "Effects Random 1.0  by JeyB", false);
    show (m, menu, [this] (int r)
    {
        if (r >= 75 && onScale != nullptr) onScale ((float) r / 100.0f);
        if (r == 1) p.useHostBpm();
        if (r == 2) { p.ui.viewStart = 0; p.ui.viewLength = (double) p.length(); ++p.revision; }
    });
}

bool MainView::isInterestedInFileDrag (const juce::StringArray& f)
{
    return f.size() > 0 && juce::File (f[0]).hasFileExtension ("wav;aif;aiff;flac;mp3");
}

void MainView::filesDropped (const juce::StringArray& f, int, int)
{
    canvas.dropHighlight = false;
    if (f.size() > 0)
        p.loadFile (juce::File (f[0]));
}
} // namespace jeyb

//==============================================================================
EffectsRandomEditor::EffectsRandomEditor (EffectsRandomProcessor& p) : AudioProcessorEditor (p), view (p, lf)
{
    using V = jeyb::MainView;
    setLookAndFeel (&lf);
    addAndMakeVisible (view);
    view.onScale = [this] (float s) { setSize (juce::roundToInt (V::W * s), juce::roundToInt (V::H * s)); };

    setResizable (true, true);
    setResizeLimits (juce::roundToInt (V::W * 0.7), juce::roundToInt (V::H * 0.7), juce::roundToInt (V::W * 1.6), juce::roundToInt (V::H * 1.6));
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) V::W / V::H);

    // Que quepa en pantallas pequenas
    float s = 1.0f;
    if (const auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        s = juce::jlimit (0.7f, 1.0f, juce::jmin ((float) d->userBounds.getWidth() * 0.92f / V::W, (float) d->userBounds.getHeight() * 0.85f / V::H));
    setSize (juce::roundToInt (V::W * s), juce::roundToInt (V::H * s));
}

EffectsRandomEditor::~EffectsRandomEditor() { setLookAndFeel (nullptr); }

void EffectsRandomEditor::resized()
{
    view.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) jeyb::MainView::W));
}
