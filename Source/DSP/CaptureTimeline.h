#pragma once

#include "DspUtils.h"
#include "../Model/Types.h"
#include <atomic>
#include <memory>

namespace jeyb
{
struct HostInfo
{
    bool   known = false;       // el DAW informa de su transporte
    bool   playing = false;
    double seconds = 0.0;
    double ppq = 0.0;
    double bpm = 120.0;
    int    tsNum = 4, tsDen = 4;
};

/*  Graba lo que pasa por el plugin mientras el DAW reproduce.
    arm() reserva la memoria en el hilo de mensajes; process() no reserva ni bloquea.  */
class CaptureTimeline
{
public:
    static constexpr double maxSeconds = 300.0;
    enum State { idle, armed, recording, finished };

    State getState() const noexcept { return (State) state.load (std::memory_order_acquire); }
    double getSeconds() const noexcept { return written.load (std::memory_order_relaxed) / rate; }

    // Hilo de mensajes. Solo toca la memoria cuando el hilo de audio no la usa (idle).
    void arm (double sampleRate)
    {
        if (getState() != idle)
            return;
        rate = sampleRate;
        capacity = (int) (sampleRate * maxSeconds);
        storage.setSize (2, capacity, false, false, true);
        written.store (0, std::memory_order_relaxed);
        stopRequested.store (false);
        state.store (armed, std::memory_order_release);
    }

    void stop() noexcept { stopRequested.store (true); }

    // Hilo de mensajes, por si el DAW ya no llama a processBlock
    void forceStop() noexcept
    {
        int s = armed;
        if (state.compare_exchange_strong (s, idle))
            return;
        s = recording;
        state.compare_exchange_strong (s, finished);
    }

    void process (const Buffer& in, const HostInfo& h) noexcept
    {
        auto s = getState();
        const int n = in.getNumSamples();
        if (n <= 0 || in.getNumChannels() <= 0 || (s != armed && s != recording))
            return;

        if (stopRequested.exchange (false))
        {
            state.store (s == armed ? idle : finished, std::memory_order_release);
            return;
        }

        if (s == armed)
        {
            // Con transporte: al dar al play. Sin transporte (standalone): al oir algo.
            const bool go = h.known ? h.playing : in.getMagnitude (0, 0, n) > 0.0032f;
            if (! go)
                return;
            start = h;
            expected = h.seconds;
            s = recording;
            state.store (recording, std::memory_order_release);
        }

        const int w = written.load (std::memory_order_relaxed);
        if (h.known && (! h.playing || std::abs (h.seconds - expected) > 0.25))
        {
            state.store (finished, std::memory_order_release);   // stop, o salto de posicion
            return;
        }

        const int m = juce::jmin (n, capacity - w);
        for (int ch = 0; ch < 2; ++ch)
            storage.copyFrom (ch, w, in, juce::jmin (ch, in.getNumChannels() - 1), 0, m);
        written.store (w + m, std::memory_order_release);
        expected = h.seconds + n / rate;

        if (w + m >= capacity)
            state.store (finished, std::memory_order_release);
    }

    // Hilo de mensajes: recoge la grabacion terminada
    std::shared_ptr<Buffer> take (HostInfo& where)
    {
        if (getState() != finished)
            return nullptr;
        const int n = written.load (std::memory_order_acquire);
        where = start;
        std::shared_ptr<Buffer> out;
        if (n > (int) (rate * 0.05))
        {
            out = std::make_shared<Buffer> (2, n);
            for (int ch = 0; ch < 2; ++ch)
                out->copyFrom (ch, 0, storage, ch, 0, n);
        }
        storage.setSize (0, 0);
        state.store (idle, std::memory_order_release);
        return out;
    }

    // Copia de picos para dibujar mientras graba
    float peakAt (int startSample, int n) const
    {
        const int w = written.load (std::memory_order_acquire);
        n = juce::jmin (n, w - startSample);
        return n > 0 && startSample >= 0 ? storage.getMagnitude (0, startSample, n) : 0.0f;
    }

private:
    Buffer storage;
    int capacity = 0;
    double rate = 44100.0, expected = 0.0;
    HostInfo start;
    std::atomic<int> written { 0 }, state { idle };
    std::atomic<bool> stopRequested { false };
};
} // namespace jeyb
