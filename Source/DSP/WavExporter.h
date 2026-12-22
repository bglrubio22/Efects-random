#pragma once

#include "DspUtils.h"

namespace jeyb
{
inline bool writeWav24 (const juce::File& file, const Buffer& b, double sampleRate)
{
    if (b.getNumSamples() <= 0 || sampleRate <= 0.0)
        return false;

    file.getParentDirectory().createDirectory();
    file.deleteFile();
    std::unique_ptr<juce::OutputStream> stream (file.createOutputStream());
    if (stream == nullptr)
        return false;

    juce::WavAudioFormat wav;
    auto writer = wav.createWriterFor (stream, juce::AudioFormatWriterOptions{}.withSampleRate (sampleRate)
                                                                              .withNumChannels (b.getNumChannels())
                                                                              .withBitsPerSample (24));
    return writer != nullptr && writer->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}
} // namespace jeyb
