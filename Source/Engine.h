// TAPDAW - por TAPELAB
// Motor de audio para JUCE: une el núcleo (Core/EngineCore.h, sin JUCE) con el
// dispositivo de audio. Todo el trabajo de sonido está en el núcleo.
#pragma once

#include "Common.h"
#include "Sample.h"
#include "Core/EngineCore.h"

namespace tap
{
    class AudioEngine : public EngineCore,
                        public juce::AudioSource
    {
    public:
        AudioEngine() = default;
        ~AudioEngine() override { stop(); }

        // Abre el dispositivo de audio por defecto. Devuelve un texto de error (vacío si todo va bien).
        juce::String start()
        {
            const juce::String err = deviceManager.initialise (0, 2, nullptr, true);
            player.setSource (this);
            deviceManager.addAudioCallback (&player);
            return err;
        }

        void stop()
        {
            deviceManager.removeAudioCallback (&player);
            player.setSource (nullptr);
        }

        //==============================================================================
        // juce::AudioSource
        void prepareToPlay (int /*samplesPerBlockExpected*/, double sampleRate) override
        {
            setSampleRate (sampleRate);
        }

        void releaseResources() override {}

        void getNextAudioBlock (const juce::AudioSourceChannelInfo& info) override
        {
            juce::ScopedNoDenormals noDenormals;

            juce::AudioBuffer<float>* buffer = info.buffer;
            buffer->clear (info.startSample, info.numSamples);

            const int numCh = buffer->getNumChannels();

            if (numCh < 1)
                return;

            float* outL = buffer->getWritePointer (0, info.startSample);
            float* outR = numCh > 1 ? buffer->getWritePointer (1, info.startSample) : nullptr;

            renderBlock (outL, outR, info.numSamples);
        }

        juce::AudioDeviceManager deviceManager;

    private:
        juce::AudioSourcePlayer player;
    };
}
