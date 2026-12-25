#pragma once

#include <alsa/asoundlib.h>
#include <cstdint>
#include <string>

class AlsaCapture
{
public:
    AlsaCapture(
        const std::string& device,
        unsigned int rate = 48000,
        unsigned int channels = 1
    );

    ~AlsaCapture();

    AlsaCapture(const AlsaCapture&) = delete;

    AlsaCapture& operator=(
        const AlsaCapture&
    ) = delete;

    snd_pcm_sframes_t readFrames(
        int16_t* buffer,
        snd_pcm_uframes_t frames
    );

private:
    snd_pcm_t* pcm_ = nullptr;
}; 