#pragma once

#include "UI/WaveCanvas.h"

namespace jeyb
{
class ToolButton;

// Tarjeta de un efecto: elegirlo y ajustar su MIX
class FxCard : public juce::Component
{
public:
    FxCard (Ctx, int fx);
    void refresh();
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }

private:
    Ctx ctx;
    int fx;
    ValueControl mix;
    int shownState = -1;
};

// Panel derecho: PRESETS / EDIT / MORE
class EditPanel : public juce::Component
{
public:
    explicit EditPanel (Ctx);
    void refresh();
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void rebuild();
    void layoutTab();
    const FxSettings& current() const;
    bool editingZone() const;
    void change (const std::function<void (FxSettings&)>&);
    juce::Rectangle<int> body() const;
    juce::Rectangle<float> onSwitch() const;

    Ctx ctx;
    Segments tabs, modes, exportSeg;
    Btn solo, minus, plus;
    ValueControl dial, k1, k2, k3;
    std::array<std::unique_ptr<ValueControl>, 3> extras;
    juce::OwnedArray<Btn> presets;
    int shownFx = -1, shownTab = -1, shownZone = -1;
    bool shownOn = false;
};

class MainView : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit MainView (EffectsRandomProcessor&, JeyBLookAndFeel&);
    ~MainView() override;

    static constexpr int W = 1180, H = 760;
    std::function<void (float)> onScale;

    void refresh();
    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { canvas.dropHighlight = true; canvas.repaint(); }
    void fileDragExit (const juce::StringArray&) override            { canvas.dropHighlight = false; canvas.repaint(); }
    void filesDropped (const juce::StringArray&, int, int) override;

private:
    void timerCallback() override { refresh(); }
    void listenClicked();
    void dragOut();
    void saveAs();
    void snapMenu();
    void randomMenu();
    void mainMenu();
    void show (juce::PopupMenu&, juce::Component&, std::function<void (int)>);

    EffectsRandomProcessor& p;
    JeyBLookAndFeel& lf;
    Ctx ctx;
    WaveCanvas canvas;
    juce::OwnedArray<FxCard> cards;
    EditPanel panel;
    juce::OwnedArray<juce::Component> tools;
    Btn listen, live, random, menu;
    Btn clear, undo, redo, play, loop, toDaw, snap, shape;
    ValueControl bpm, output;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::TooltipWindow tips { this, 700 };
    float lastMeter[2] = { -1, -1 };
    juce::String lastMessage;
    bool lastManual = false;
};
} // namespace jeyb

class EffectsRandomEditor : public juce::AudioProcessorEditor, public juce::DragAndDropContainer
{
public:
    explicit EffectsRandomEditor (EffectsRandomProcessor&);
    ~EffectsRandomEditor() override;
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (jeyb::Palette::lavenderBottom); }

private:
    jeyb::JeyBLookAndFeel lf;
    jeyb::MainView view;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EffectsRandomEditor)
};
