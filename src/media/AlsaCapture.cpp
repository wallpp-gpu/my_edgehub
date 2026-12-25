#include "media/AlsaCapture.h"

#include <iostream>
#include <stdexcept>

namespace
{
void checkAlsa(int result, const char* name)
{
    if (result < 0)
    {
        throw std::runtime_error(
            std::string(name) + ": " +
            snd_strerror(result)
        );
    }
}
}

AlsaCapture::AlsaCapture(
    const std::string& device,
    unsigned int rate,
    unsigned int channels)
{
    checkAlsa(
        snd_pcm_open(
            &pcm_,
            device.c_str(),
            SND_PCM_STREAM_CAPTURE,
            0
        ),
        "snd_pcm_open"
    );

    try
    {
        checkAlsa(
            snd_pcm_set_params(
                pcm_,
                SND_PCM_FORMAT_S16_LE,
                SND_PCM_ACCESS_RW_INTERLEAVED,
                channels,
                rate,
                1,
                100000
            ),
            "snd_pcm_set_params"
        );

        snd_pcm_uframes_t bufferSize = 0;
        snd_pcm_uframes_t periodSize = 0;

        checkAlsa(
            snd_pcm_get_params(
                pcm_,
                &bufferSize,
                &periodSize
            ),
            "snd_pcm_get_params"
        );

        std::cout << "Audio device: "
                  << device << '\n';

        std::cout << "Rate: "
                  << rate << " Hz\n";

        std::cout << "Channels: "
                  << channels << '\n';

        std::cout << "Buffer: "
                  << bufferSize << " frames\n";

        std::cout << "Period: "
                  << periodSize << " frames\n";
    }
    catch (...)
    {
        snd_pcm_close(pcm_);
        pcm_ = nullptr;
        throw;
    }
}

snd_pcm_sframes_t AlsaCapture::readFrames(
    int16_t* buffer,
    snd_pcm_uframes_t frames)
{
    auto result = snd_pcm_readi(
        pcm_,
        buffer,
        frames
    );

    if (result < 0)
    {
        std::cerr << "Audio read error: "
                  << snd_strerror(result)
                  << '\n';

        checkAlsa(
            snd_pcm_recover(
                pcm_,
                static_cast<int>(result),
                1
            ),
            "snd_pcm_recover"
        );

        return 0;
    }

    return result;
}

AlsaCapture::~AlsaCapture()
{
    if (pcm_)
    {
        snd_pcm_drop(pcm_);
        snd_pcm_close(pcm_);
    }
}