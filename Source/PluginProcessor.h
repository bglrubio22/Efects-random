#pragma once

#include <JuceHeader.h>
#include <atomic>
#include <deque>
#include <functional>
#include "Model/Types.h"
#include "DSP/CaptureTimeline.h"
#include "DSP/RandomPlacer.h"
#include "DSP/RenderEngine.h"

enum class Tool { pencil, eraser, scissors, dropper };
enum class ExportMode { full, wet, zone };

class EffectsRandomProcessor : public juce::AudioProcessor,
                               private juce::AudioProcessorValueTreeState::Listener,
                               private juce::Timer
{
public:
    EffectsRandomProcessor();
    ~EffectsRandomProcessor() override;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                         { return true; }
    const juce::String getName() const override             { return JucePlugin_Name; }
    bool acceptsMidi() const override                       { return false; }
    bool producesMidi() const override                      { return false; }
    double getTailLengthSeconds() const override            { return 0.0; }
    int getNumPrograms() override                           { return 1; }
    int getCurrentProgram() override                        { return 0; }
    void setCurrentProgram (int) override                   {}
    const juce::String getProgramName (int) override        { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    //== Todo lo que sigue se llama desde el hilo de mensajes ==
    juce::AudioProcessorValueTreeState apvts;
    juce::RangedAudioParameter* mixParam (int fx) const     { return apvts.getParameter (juce::String (jeyb::fxInfo (fx).id) + "_mix"); }
    juce::RangedAudioParameter* onParam (int fx) const      { return apvts.getParameter (juce::String (jeyb::fxInfo (fx).id) + "_on"); }
    bool isLive() const                                     { return liveValue->load() > 0.5f; }
    void setLive (bool);

    // Documento. beginEdit() guarda un paso de deshacer; changed() lanza el render.
    const jeyb::Document& doc() const                       { return document; }
    void beginEdit();
    void edit (const std::function<void (jeyb::Document&)>&);
    void undo();
    void redo();
    bool canUndo() const                                    { return ! undoStack.empty(); }
    bool canRedo() const                                    { return ! redoStack.empty(); }
    void clearZones();

    const jeyb::Timeline& timeline() const                  { return tl; }
    void setManualBpm (double);
    void useHostBpm();

    // Captura y carga
    void toggleListen();
    jeyb::CaptureTimeline::State captureState() const       { return capture.getState(); }
    const jeyb::CaptureTimeline& captureData() const        { return capture; }
    bool loadFile (const juce::File&);
    bool hasAudio() const                                   { return dry != nullptr; }
    juce::int64 length() const                              { return dry != nullptr ? dry->getNumSamples() : 0; }
    std::shared_ptr<const jeyb::Rendered> rendered() const  { return latest; }
    bool isRendering() const                                { return jobsPending.load() > 0; }
    const std::vector<jeyb::Word>& words() const            { return wordList; }

    // Escucha
    void togglePreview();
    bool isPreviewing() const                               { return previewOn.load(); }
    void setCursor (juce::int64 sample);
    double playheadSample() const;                          // -1 si no hay nada que mostrar
    bool hostPlaying() const                                { return uiHostPlaying.load(); }
    double hostBpm() const                                  { return uiHostBpm.load(); }
    float outLevel (int ch) const                           { return meters[(size_t) ch].load(); }

    std::atomic<bool> loopOn { false }, wetSolo { false };

    void randomise();
    jeyb::RandomOptions randomOptions;

    // Exportacion
    ExportMode exportMode = ExportMode::full;
    juce::File exportForDrag();
    bool exportTo (const juce::File&);
    juce::String exportName() const;
    void exported();

    // Estado de la interfaz (se conserva al cerrar la ventana)
    struct UiState
    {
        int fx = jeyb::fxThrow;
        int zone = 0;                       // 0 = ninguna
        Tool tool = Tool::pencil;
        bool snap = true, shape = false, confirmListen = false;
        int snapIndex = 1;                  // 1/4 1/8 1/16 1/32 PALABRA
        double viewStart = 0, viewLength = 0;
        int tab = 1;
        juce::String message;
        juce::uint32 messageUntil = 0;
        bool copied = false;
        jeyb::FxSettings copiedSettings;
        int copiedFx = 0;
    } ui;
    void say (const juce::String&);
    void showAll();
    int revision = 0;                       // cambia cuando hay algo nuevo que dibujar
    void renderNowForTests();

private:
    using RenderedPtr = std::shared_ptr<const jeyb::Rendered>;

    void parameterChanged (const juce::String&, float) override;
    void timerCallback() override;
    void setAudio (std::shared_ptr<const jeyb::Buffer>, const jeyb::Timeline&, bool resetZones);
    void scheduleRender();
    void startRender();
    void publish (RenderedPtr);
    jeyb::RenderSettings renderSettings() const;
    void updateLoopRange();
    jeyb::Buffer exportBuffer() const;
    void convertToHostRate();

    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    std::atomic<float>* outputValue = nullptr;
    std::atomic<float>* liveValue = nullptr;
    std::array<std::atomic<float>*, jeyb::numFx> onValues {}, mixValues {};

    // Documento (hilo de mensajes). stateLock lo protege del guardado, que algunos DAW piden desde otro hilo.
    mutable juce::CriticalSection stateLock;
    jeyb::Document document;
    jeyb::Timeline tl;
    std::shared_ptr<const jeyb::Buffer> dry;
    std::vector<jeyb::Word> wordList;
    std::deque<jeyb::Document> undoStack, redoStack;
    juce::MemoryBlock pendingState;
    mutable juce::MemoryBlock flacCache;
    mutable float flacGain = 1.0f;
    RenderedPtr latest;

    // Render en segundo plano
    juce::ThreadPool pool { 1 };
    std::atomic<int> jobId { 0 }, jobsPending { 0 };
    std::atomic<bool> renderWanted { false };
    std::atomic<juce::uint32> renderAt { 0 };
    juce::CriticalSection doneLock;
    RenderedPtr done;

    // Entrega al hilo de audio: cajas que cambian de dueno con operaciones atomicas
    std::atomic<RenderedPtr*> incoming { nullptr };
    RenderedPtr* active = nullptr;
    juce::AbstractFifo retiredFifo { 32 };
    std::array<RenderedPtr*, 32> retired {};
    void emptyRetired();

    // Hilo de audio
    jeyb::CaptureTimeline capture;
    jeyb::HostInfo host;
    juce::SmoothedValue<float> renderedAmount { 0.0f }, outGain { 1.0f };
    double readPos = 0;
    std::atomic<bool> previewOn { false };
    std::atomic<juce::int64> previewPos { 0 }, previewSeek { -1 }, loopStart { 0 }, loopEnd { 0 };
    std::atomic<double> tlStartSeconds { 0.0 };
    std::atomic<double> uiPlayhead { -1.0 }, uiHostBpm { 120.0 };
    std::atomic<bool> uiHostPlaying { false };
    std::atomic<int> uiTsNum { 4 }, uiTsDen { 4 };
    std::array<std::atomic<float>, 2> meters { };
    double rate = 44100.0;
    int exportCounter = 1;
    juce::uint32 stopDeadline = 0;

    JUCE_DECLARE_WEAK_REFERENCEABLE (EffectsRandomProcessor)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EffectsRandomProcessor)
};
