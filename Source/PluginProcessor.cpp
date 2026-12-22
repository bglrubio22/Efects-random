#include "PluginProcessor.h"
#include "DSP/WavExporter.h"
#include "UI/Palette.h"
#ifndef EFFECTS_RANDOM_NO_EDITOR
 #include "PluginEditor.h"
#endif

using namespace jeyb;

juce::AudioProcessorValueTreeState::ParameterLayout EffectsRandomProcessor::layout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "output", 1 }, "Output",
                                                        juce::NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f));
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "live", 1 }, "Live", true));
    for (int i = 0; i < numFx; ++i)
    {
        const auto& in = fxInfo (i);
        const juce::String id (in.id), name (in.name);
        l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id + "_on", 1 }, name + " On", true));
        l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id + "_mix", 1 }, name + " Mix",
                                                            juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), in.defaultMix));
    }
    return l;
}

EffectsRandomProcessor::EffectsRandomProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", layout())
{
    outputValue = apvts.getRawParameterValue ("output");
    liveValue = apvts.getRawParameterValue ("live");
    for (int i = 0; i < numFx; ++i)
    {
        const juce::String id (fxInfo (i).id);
        onValues[(size_t) i] = apvts.getRawParameterValue (id + "_on");
        mixValues[(size_t) i] = apvts.getRawParameterValue (id + "_mix");
        apvts.addParameterListener (id + "_on", this);
        apvts.addParameterListener (id + "_mix", this);
    }
    startTimerHz (30);
}

EffectsRandomProcessor::~EffectsRandomProcessor()
{
    stopTimer();
    for (int i = 0; i < numFx; ++i)
    {
        const juce::String id (fxInfo (i).id);
        apvts.removeParameterListener (id + "_on", this);
        apvts.removeParameterListener (id + "_mix", this);
    }
    ++jobId;
    pool.removeAllJobs (true, 20000);
    delete incoming.exchange (nullptr);
    delete active;
    emptyRetired();
}

bool EffectsRandomProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    return in == out && (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo());
}

void EffectsRandomProcessor::prepareToPlay (double sr, int)
{
    rate = sr > 0 ? sr : 44100.0;
    renderedAmount.reset (rate, 0.005);
    outGain.reset (rate, 0.02);
    outGain.setCurrentAndTargetValue (dbToGain (outputValue->load()));
}

//==============================================================================
void EffectsRandomProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    midi.clear();
    const int n = buffer.getNumSamples();
    const int chs = juce::jmin (2, buffer.getNumChannels());
    if (n <= 0 || chs <= 0)
        return;

    // Transporte del DAW
    host.known = false;
    if (auto* ph = getPlayHead())
    {
        if (const auto pos = ph->getPosition())
        {
            if (const auto b = pos->getBpm(); b.hasValue() && *b > 1.0)
                host.bpm = *b;
            if (const auto ts = pos->getTimeSignature(); ts.hasValue() && ts->numerator > 0 && ts->denominator > 0)
            {
                host.tsNum = ts->numerator;
                host.tsDen = ts->denominator;
            }
            const auto samples = pos->getTimeInSamples();
            const auto secs = pos->getTimeInSeconds();
            if (wrapperType != wrapperType_Standalone && (samples.hasValue() || secs.hasValue()))
            {
                host.known = true;
                host.playing = pos->getIsPlaying();
                host.seconds = samples.hasValue() ? (double) *samples / rate : *secs;
                host.ppq = pos->getPpqPosition().orFallback (host.seconds * host.bpm / 60.0);
            }
        }
    }
    if (! host.known)
        host.playing = false;
    uiHostPlaying.store (host.playing);
    uiHostBpm.store (host.bpm);
    uiTsNum.store (host.tsNum);
    uiTsDen.store (host.tsDen);

    capture.process (buffer, host);
    const auto cs = capture.getState();
    const bool listening = cs == CaptureTimeline::armed || cs == CaptureTimeline::recording;

    // Render nuevo: se mezcla con el anterior durante este bloque para que no haya clic
    RenderedPtr* old = nullptr;
    if (retiredFifo.getFreeSpace() > 0)
    {
        if (auto* fresh = incoming.exchange (nullptr, std::memory_order_acq_rel))
        {
            old = active;
            active = fresh;
        }
    }

    const Rendered* r = active != nullptr ? active->get() : nullptr;
    const Rendered* o = old != nullptr ? old->get() : nullptr;
    if (r != nullptr && std::abs (r->sampleRate - rate) > 0.5)
        r = nullptr;

    const bool preview = previewOn.load() && r != nullptr && ! listening;
    const juce::int64 total = r != nullptr ? r->full.getNumSamples() : 0;
    bool want = false;

    if (const auto seek = previewSeek.exchange (-1); seek >= 0)
        previewPos.store (seek);

    if (preview)
    {
        readPos = (double) previewPos.load();
        want = true;
    }
    else if (r != nullptr && r->hasFx && host.playing && ! listening && liveValue->load() > 0.5f)
    {
        const double p = std::round ((host.seconds - tlStartSeconds.load()) * rate);
        if (p > -(double) n && p < (double) total)
        {
            readPos = p;
            want = true;
        }
    }

    renderedAmount.setTargetValue (want ? 1.0f : 0.0f);
    const bool solo = wetSolo.load();
    const bool looping = preview && loopOn.load();
    const auto ls = loopStart.load(), le = loopEnd.load();
    auto pos = (juce::int64) readPos;

    if (r != nullptr && (want || renderedAmount.isSmoothing() || renderedAmount.getCurrentValue() > 0.0f))
    {
        for (int i = 0; i < n; ++i)
        {
            const float a = renderedAmount.getNextValue();
            float v[2] = { 0.0f, 0.0f };
            if (pos >= 0 && pos < total)
                for (int ch = 0; ch < 2; ++ch)
                    v[ch] = solo ? r->wetSample (ch, pos) : r->full.getSample (ch, (int) pos);

            if (o != nullptr && pos >= 0)
            {
                const float f = (float) (i + 1) / (float) n;
                for (int ch = 0; ch < 2; ++ch)
                {
                    const float prev = pos < o->full.getNumSamples() ? (solo ? o->wetSample (ch, pos) : o->full.getSample (ch, (int) pos)) : 0.0f;
                    v[ch] = prev + (v[ch] - prev) * f;
                }
            }

            if (chs == 1)
                v[0] = 0.5f * (v[0] + v[1]);
            for (int ch = 0; ch < chs; ++ch)
            {
                auto& s = *buffer.getWritePointer (ch, i);
                s += (v[ch] - s) * a;
            }

            ++pos;
            if (looping && le > ls && pos >= le)
                pos = ls;
        }
        readPos = (double) pos;
    }
    else
    {
        renderedAmount.setCurrentAndTargetValue (want ? 1.0f : 0.0f);
    }

    if (preview)
    {
        if (pos >= total)
        {
            previewOn.store (false);
            pos = 0;
        }
        previewPos.store (pos);
    }

    if (old != nullptr)
    {
        const auto scope = retiredFifo.write (1);
        if (scope.blockSize1 > 0)
            retired[(size_t) scope.startIndex1] = old;
    }

    // Posicion del cabezal
    if (preview)
        uiPlayhead.store ((double) pos);
    else if (host.playing)
        uiPlayhead.store ((host.seconds - tlStartSeconds.load()) * rate);
    else
        uiPlayhead.store ((double) previewPos.load());

    outGain.setTargetValue (dbToGain (outputValue->load()));
    if (outGain.isSmoothing() || std::abs (outGain.getTargetValue() - 1.0f) > 1.0e-6f)
        outGain.applyGain (buffer, n);

    for (int ch = 0; ch < 2; ++ch)
    {
        const float m = buffer.getMagnitude (juce::jmin (ch, chs - 1), 0, n);
        const float prev = meters[(size_t) ch].load();
        meters[(size_t) ch].store (juce::jmax (m, prev * std::exp (-(float) n / (float) (rate * 0.25))));
    }
}

//==============================================================================
void EffectsRandomProcessor::parameterChanged (const juce::String&, float)
{
    scheduleRender();
}

void EffectsRandomProcessor::setLive (bool on)
{
    if (auto* p = apvts.getParameter ("live"))
        p->setValueNotifyingHost (on ? 1.0f : 0.0f);
}

void EffectsRandomProcessor::scheduleRender()
{
    renderAt.store (juce::Time::getMillisecondCounter() + 120);
    renderWanted.store (true);
}

RenderSettings EffectsRandomProcessor::renderSettings() const
{
    RenderSettings s;
    for (size_t i = 0; i < numFx; ++i)
    {
        s.on[i] = onValues[i]->load() > 0.5f;
        s.mix[i] = mixValues[i]->load() * 0.01f;
    }
    return s;
}

void EffectsRandomProcessor::startRender()
{
    renderWanted.store (false);
    if (dry == nullptr)
        return;

    const int id = ++jobId;
    ++jobsPending;
    pool.addJob ([this, id, d = dry, docCopy = document, t = tl, rs = renderSettings()]
    {
        auto out = renderDocument (d, docCopy, t, rs, [this, id] { return jobId.load() != id; });
        if (out != nullptr)
        {
            const juce::ScopedLock sl (doneLock);
            done = out;
        }
        --jobsPending;
    });
}

void EffectsRandomProcessor::publish (RenderedPtr r)
{
    latest = r;
    delete incoming.exchange (new RenderedPtr (r), std::memory_order_acq_rel);
    ++revision;
}

void EffectsRandomProcessor::emptyRetired()
{
    const auto scope = retiredFifo.read (retiredFifo.getNumReady());
    scope.forEach ([this] (int i) { delete retired[(size_t) i]; retired[(size_t) i] = nullptr; });
}

void EffectsRandomProcessor::renderNowForTests()
{
    startRender();
    while (jobsPending.load() > 0)
        juce::Thread::sleep (2);
    timerCallback();
}

void EffectsRandomProcessor::timerCallback()
{
    emptyRetired();

    // Si el DAW no esta procesando audio, nadie atiende la peticion de parar
    if (stopDeadline != 0 && (juce::int32) (juce::Time::getMillisecondCounter() - stopDeadline) >= 0)
    {
        stopDeadline = 0;
        capture.forceStop();
        ++revision;
    }

    if (capture.getState() == CaptureTimeline::finished)
    {
        HostInfo where;
        if (auto audio = capture.take (where))
        {
            Timeline t;
            t.sampleRate = rate;
            t.bpm = where.bpm;
            t.tsNum = where.tsNum;
            t.tsDen = where.tsDen;
            if (where.known)
            {
                t.startPpq = where.ppq;
                t.startSeconds = where.seconds;
            }
            setAudio (audio, t, true);
            say (utf8 ("Voz capturada. Elige un efecto y dibuja encima."));
        }
        else
        {
            say (utf8 ("La captura era demasiado corta."));
        }
        ++revision;
    }

    if (dry != nullptr && std::abs (tl.sampleRate - rate) > 0.5 && getSampleRate() > 0)
        convertToHostRate();

    if (renderWanted.load() && (juce::int32) (juce::Time::getMillisecondCounter() - renderAt.load()) >= 0)
        startRender();

    RenderedPtr r;
    {
        const juce::ScopedLock sl (doneLock);
        r.swap (done);
    }
    if (r != nullptr && r->dry == dry)
        publish (r);
}

void EffectsRandomProcessor::setAudio (std::shared_ptr<const Buffer> audio, const Timeline& t, bool resetZones)
{
    previewOn.store (false);
    auto w = detectWords (*audio, t.sampleRate);
    {
        const juce::ScopedLock sl (stateLock);
        dry = audio;
        tl = t;
        wordList = std::move (w);
        flacCache.reset();
        if (resetZones)
        {
            document.zones.clear();
            undoStack.clear();
            redoStack.clear();
            ui.zone = 0;
        }
    }
    tlStartSeconds.store (tl.startSeconds);
    previewSeek.store (0);
    previewPos.store (0);
    showAll();
    startRender();
    ++revision;
}

void EffectsRandomProcessor::showAll()
{
    ui.viewStart = 0;
    // De entrada, 8 compases: suficiente para pintar sobre palabras
    ui.viewLength = juce::jmin ((double) length(), 8.0 * tl.beatsPerBar() * tl.samplesPerBeat());
}

void EffectsRandomProcessor::convertToHostRate()
{
    const double ratio = tl.sampleRate / rate;
    const int n = (int) std::floor (dry->getNumSamples() / ratio);
    auto out = std::make_shared<Buffer> (2, juce::jmax (1, n));
    Buffer src (*dry);
    if (ratio > 1.0)
    {
        Biquad lp;
        lp.lowPass (tl.sampleRate, rate * 0.46);
        filterBuffer (src, lp);
    }
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < n; ++i)
            out->setSample (ch, i, hermite (src.getReadPointer (ch), src.getNumSamples(), i * ratio));

    auto scale = [ratio] (Document& d)
    {
        for (auto& z : d.zones)
        {
            z.start = (juce::int64) std::llround ((double) z.start / ratio);
            z.end = (juce::int64) std::llround ((double) z.end / ratio);
        }
    };
    {
        const juce::ScopedLock sl (stateLock);
        scale (document);
        for (auto& d : undoStack) scale (d);
        for (auto& d : redoStack) scale (d);
    }
    auto t = tl;
    t.sampleRate = rate;
    setAudio (out, t, false);
}

//==============================================================================
void EffectsRandomProcessor::beginEdit()
{
    undoStack.push_back (document);
    if (undoStack.size() > 100)
        undoStack.pop_front();
    redoStack.clear();
}

void EffectsRandomProcessor::edit (const std::function<void (Document&)>& f)
{
    {
        const juce::ScopedLock sl (stateLock);
        f (document);
    }
    if (document.find (ui.zone) == nullptr)
        ui.zone = 0;
    updateLoopRange();
    scheduleRender();
    ++revision;
}

void EffectsRandomProcessor::undo()
{
    if (undoStack.empty())
        return;
    redoStack.push_back (document);
    auto d = undoStack.back();
    undoStack.pop_back();
    edit ([&d] (Document& x) { x = d; });
}

void EffectsRandomProcessor::redo()
{
    if (redoStack.empty())
        return;
    undoStack.push_back (document);
    auto d = redoStack.back();
    redoStack.pop_back();
    edit ([&d] (Document& x) { x = d; });
}

void EffectsRandomProcessor::clearZones()
{
    if (document.zones.empty())
        return;
    beginEdit();
    edit ([] (Document& d) { d.zones.clear(); });
}

void EffectsRandomProcessor::updateLoopRange()
{
    if (const auto* z = document.find (ui.zone))
    {
        const auto margin = (juce::int64) (tl.samplesPerBeat() * tl.beatsPerBar() * 0.5);
        loopStart.store (juce::jmax ((juce::int64) 0, z->start - leadSamples (*z, tl) - margin));
        loopEnd.store (juce::jmin (length(), z->end + margin));
    }
    else
    {
        loopStart.store ((juce::int64) juce::jmax (0.0, ui.viewStart));
        loopEnd.store (juce::jmin (length(), (juce::int64) (ui.viewStart + ui.viewLength)));
    }
}

void EffectsRandomProcessor::setManualBpm (double b)
{
    {
        const juce::ScopedLock sl (stateLock);
        // Los compases se mueven alrededor del principio de la captura
        tl.bpm = juce::jlimit (40.0, 240.0, b);
        tl.bpmManual = true;
    }
    scheduleRender();
    ++revision;
}

void EffectsRandomProcessor::useHostBpm()
{
    {
        const juce::ScopedLock sl (stateLock);
        tl.bpm = uiHostBpm.load();
        tl.bpmManual = false;
    }
    scheduleRender();
    ++revision;
}

//==============================================================================
void EffectsRandomProcessor::toggleListen()
{
    ui.confirmListen = false;
    const auto s = capture.getState();
    if (s == CaptureTimeline::idle)
    {
        previewOn.store (false);
        stopDeadline = 0;
        capture.arm (rate);
    }
    else if (s != CaptureTimeline::finished)
    {
        capture.stop();
        stopDeadline = juce::Time::getMillisecondCounter() + 300;
    }
    ++revision;
}

bool EffectsRandomProcessor::loadFile (const juce::File& f)
{
    juce::AudioFormatManager m;
    m.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (m.createReaderFor (f));
    if (reader == nullptr || reader->lengthInSamples < 64 || reader->sampleRate <= 0)
    {
        say (utf8 ("No puedo abrir ese archivo. Usa WAV, AIFF, FLAC o MP3."));
        return false;
    }
    const auto n = (int) juce::jmin (reader->lengthInSamples, (juce::int64) (reader->sampleRate * CaptureTimeline::maxSeconds));
    auto b = std::make_shared<Buffer> (2, n);
    b->clear();
    reader->read (b.get(), 0, n, 0, true, true);
    if (reader->numChannels == 1)
        b->copyFrom (1, 0, *b, 0, 0, n);

    Timeline t;
    t.sampleRate = reader->sampleRate;
    t.bpm = tl.bpmManual ? tl.bpm : uiHostBpm.load();
    t.bpmManual = tl.bpmManual;
    t.tsNum = uiTsNum.load();
    t.tsDen = uiTsDen.load();
    setAudio (b, t, true);
    if (std::abs (t.sampleRate - rate) > 0.5)
        convertToHostRate();
    say (utf8 ("Archivo cargado desde el compás 1."));
    return true;
}

//==============================================================================
void EffectsRandomProcessor::togglePreview()
{
    if (previewOn.load())
    {
        previewOn.store (false);
        return;
    }
    if (dry == nullptr)
        return;
    updateLoopRange();
    if (loopOn.load())
    {
        const auto p = previewPos.load();
        if (p < loopStart.load() || p >= loopEnd.load())
            previewSeek.store (loopStart.load());
    }
    previewOn.store (true);
}

void EffectsRandomProcessor::setCursor (juce::int64 s)
{
    s = juce::jlimit ((juce::int64) 0, juce::jmax ((juce::int64) 0, length() - 1), s);
    previewSeek.store (s);
    if (! uiHostPlaying.load())
        uiPlayhead.store ((double) s);
    ++revision;
}

double EffectsRandomProcessor::playheadSample() const
{
    return dry != nullptr ? uiPlayhead.load() : -1.0;
}

void EffectsRandomProcessor::randomise()
{
    if (dry == nullptr)
    {
        say (utf8 ("Primero captura una voz con LISTEN."));
        return;
    }
    beginEdit();
    int placed = 0;
    juce::Random rng (juce::Time::getHighResolutionTicks());
    edit ([&] (Document& d) { placed = placeRandom (d, wordList, tl, length(), randomOptions, rng); });
    ui.zone = 0;
    say (placed > 0 ? juce::String (placed) + utf8 (" efectos al azar. Pulsa otra vez para cambiar.")
                    : utf8 ("No he encontrado palabras donde poner efectos."));
}

//==============================================================================
juce::String EffectsRandomProcessor::exportName() const
{
    const char* names[] = { "FULL", "WET", "ZONE" };
    return "JeyB_EffectsRandom_" + juce::String (names[(int) exportMode]) + "_" + juce::String (juce::roundToInt (tl.bpm))
         + "bpm_" + juce::String (exportCounter).paddedLeft ('0', 2) + ".wav";
}

Buffer EffectsRandomProcessor::exportBuffer() const
{
    if (dry == nullptr)
        return {};
    // Siempre con los ultimos cambios, aunque el render de fondo no haya terminado
    auto r = renderDocument (dry, document, tl, renderSettings(), [] { return false; });
    if (exportMode == ExportMode::full)
        return r->full;

    juce::int64 from = 0, to = r->full.getNumSamples();
    if (exportMode == ExportMode::zone)
    {
        const auto* z = document.find (ui.zone);
        if (z == nullptr)
            return {};
        // Solo esa zona, con su entrada y su cola
        Document one;
        one.zones.push_back (*z);
        r = renderDocument (dry, one, tl, renderSettings(), [] { return false; });
        from = juce::jmax ((juce::int64) 0, z->start - leadSamples (*z, tl));
        to = z->fx == fxThrow ? r->full.getNumSamples() : juce::jmin ((juce::int64) r->full.getNumSamples(), z->end);
        for (auto last = to; last > z->end; --last)     // recorta el silencio del final
        {
            if (std::abs (r->wetSample (0, last - 1)) > 0.0005f || std::abs (r->wetSample (1, last - 1)) > 0.0005f)
                break;
            to = last;
        }
    }

    Buffer out (2, (int) juce::jmax ((juce::int64) 1, to - from));
    for (int ch = 0; ch < 2; ++ch)
        for (auto i = from; i < to; ++i)
        {
            const bool insideZone = exportMode == ExportMode::zone && i >= document.find (ui.zone)->start && i < document.find (ui.zone)->end;
            out.setSample (ch, (int) (i - from), insideZone ? r->full.getSample (ch, (int) i) : r->wetSample (ch, i));
        }
    return out;
}

bool EffectsRandomProcessor::exportTo (const juce::File& f)
{
    const auto b = exportBuffer();
    return b.getNumSamples() > 1 && writeWav24 (f, b, tl.sampleRate);
}

juce::File EffectsRandomProcessor::exportForDrag()
{
    const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("JeyB").getChildFile ("Effects Random");
    dir.createDirectory();
    auto f = dir.getChildFile (exportName()).getNonexistentSibling (false);
    return exportTo (f) ? f : juce::File();
}

void EffectsRandomProcessor::exported()
{
    ++exportCounter;
    if (isLive())
    {
        setLive (false);
        say (utf8 ("Exportado. He apagado LIVE para que no suene doble."));
    }
    else
        say (utf8 ("Exportado."));
}

void EffectsRandomProcessor::say (const juce::String& s)
{
    ui.message = s;
    ui.messageUntil = juce::Time::getMillisecondCounter() + 4500;
    ++revision;
}

//==============================================================================
// Formato: "EFR1", XML, ganancia, FLAC de 24 bits
void EffectsRandomProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    {
        const juce::ScopedLock sl (stateLock);
        if (pendingState.getSize() > 0)
        {
            dest = pendingState;
            return;
        }
    }
    juce::XmlElement x ("EffectsRandom");
    if (auto p = apvts.copyState().createXml())
        x.addChildElement (p.release());

    const juce::ScopedLock sl (stateLock);
    x.addChildElement (toXml (document).release());
    auto* t = x.createNewChildElement ("TIMELINE");
    t->setAttribute ("sampleRate", tl.sampleRate);
    t->setAttribute ("bpm", tl.bpm);
    t->setAttribute ("manual", tl.bpmManual);
    t->setAttribute ("tsNum", tl.tsNum);
    t->setAttribute ("tsDen", tl.tsDen);
    t->setAttribute ("ppq", tl.startPpq);
    t->setAttribute ("seconds", tl.startSeconds);
    x.setAttribute ("export", (int) exportMode);
    x.setAttribute ("fx", ui.fx);

    if (dry != nullptr && flacCache.getSize() == 0)     // se codifica una sola vez por captura
    {
        const float peak = dry->getMagnitude (0, dry->getNumSamples());
        flacGain = peak > 0.999f ? peak / 0.999f : 1.0f;
        Buffer b (*dry);
        b.applyGain (1.0f / flacGain);
        std::unique_ptr<juce::OutputStream> out = std::make_unique<juce::MemoryOutputStream> (flacCache, false);
        juce::FlacAudioFormat flac;
        if (auto w = flac.createWriterFor (out, juce::AudioFormatWriterOptions{}.withSampleRate (tl.sampleRate).withNumChannels (2)
                                                                                .withBitsPerSample (24).withQualityOptionIndex (3)))
            w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    }

    juce::MemoryOutputStream o (dest, false);
    o.write ("EFR1", 4);
    o.writeString (x.toString (juce::XmlElement::TextFormat().singleLine()));
    o.writeFloat (flacGain);
    const bool audio = dry != nullptr;
    o.writeInt64 (audio ? (juce::int64) flacCache.getSize() : 0);
    if (audio)
        o.write (flacCache.getData(), flacCache.getSize());
}

void EffectsRandomProcessor::setStateInformation (const void* data, int size)
{
    if (data == nullptr || size < 16 || std::memcmp (data, "EFR1", 4) != 0)
        return;

    juce::MemoryInputStream in (data, (size_t) size, false);
    in.setPosition (4);
    const auto x = juce::parseXML (in.readString());
    if (x == nullptr || ! x->hasTagName ("EffectsRandom"))
        return;
    const float gain = in.readFloat();
    const auto bytes = in.readInt64();

    if (auto* p = x->getChildByName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*p));

    Timeline t;
    if (auto* e = x->getChildByName ("TIMELINE"))
    {
        auto num = [e] (const char* n, double def, double lo, double hi)
        {
            const double v = e->getDoubleAttribute (n, def);
            return std::isfinite (v) ? juce::jlimit (lo, hi, v) : def;
        };
        t.sampleRate = num ("sampleRate", 44100, 8000, 384000);
        t.bpm = num ("bpm", 120, 10, 999);
        t.bpmManual = e->getBoolAttribute ("manual");
        t.tsNum = juce::jlimit (1, 32, e->getIntAttribute ("tsNum", 4));
        t.tsDen = juce::jlimit (1, 32, e->getIntAttribute ("tsDen", 4));
        t.startPpq = num ("ppq", 0, -1.0e7, 1.0e7);
        t.startSeconds = num ("seconds", 0, -1.0e7, 1.0e7);
    }

    std::shared_ptr<Buffer> audio;
    if (bytes > 0 && bytes <= in.getNumBytesRemaining())
    {
        juce::FlacAudioFormat flac;
        auto* src = new juce::MemoryInputStream (juce::addBytesToPointer (data, (size_t) in.getPosition()), (size_t) bytes, true);
        std::unique_ptr<juce::AudioFormatReader> r (flac.createReaderFor (src, true));
        if (r != nullptr && r->lengthInSamples > 0 && r->lengthInSamples < (juce::int64) (400000.0 * CaptureTimeline::maxSeconds))
        {
            audio = std::make_shared<Buffer> (2, (int) r->lengthInSamples);
            r->read (audio.get(), 0, (int) r->lengthInSamples, 0, true, true);
            if (std::isfinite (gain) && gain > 1.0f)
                audio->applyGain (gain);
        }
    }

    Document d;
    if (auto* e = x->getChildByName ("DOC"))
        fromXml (*e, d);
    const int ex = juce::jlimit (0, 2, x->getIntAttribute ("export"));
    const int fx = juce::jlimit (0, (int) numFx - 1, x->getIntAttribute ("fx"));

    auto apply = [this, d, t, audio, ex, fx]
    {
        exportMode = (ExportMode) ex;
        ui.fx = fx;
        if (audio != nullptr)
            setAudio (audio, t, true);
        else
        {
            const juce::ScopedLock sl (stateLock);
            dry = nullptr;
            latest = nullptr;
            tl = t;
            delete incoming.exchange (new RenderedPtr());
        }
        edit ([&d] (Document& x2) { x2 = d; });
        undoStack.clear();
        redoStack.clear();
    };

    if (juce::MessageManager::existsAndIsCurrentThread())
    {
        apply();
        return;
    }

    // Algunos DAW cargan desde otro hilo: se aplica en el de mensajes, sin esperar (evita bloqueos).
    {
        const juce::ScopedLock sl (stateLock);
        pendingState.replaceAll (data, (size_t) size);
    }
    juce::MessageManager::callAsync ([weak = juce::WeakReference<EffectsRandomProcessor> (this), apply]
    {
        if (auto* self = weak.get())
        {
            {
                const juce::ScopedLock sl (self->stateLock);
                self->pendingState.reset();
            }
            apply();
        }
    });
}

juce::AudioProcessorEditor* EffectsRandomProcessor::createEditor()
{
#ifndef EFFECTS_RANDOM_NO_EDITOR
    return new EffectsRandomEditor (*this);
#else
    return nullptr;
#endif
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new EffectsRandomProcessor();
}
