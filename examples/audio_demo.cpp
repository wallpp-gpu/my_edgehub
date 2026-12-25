#include "media/AlsaCapture.h"

#include <iostream>
#include <fstream>
#include <vector>
#include <chrono>
#include <stdexcept>
#include <algorithm>

int main(int argc, char* argv[])
{
    try
    {
        const char* device =
            argc > 1 ? argv[1] : "default";

        constexpr unsigned int rate = 48000;
        constexpr unsigned int channels = 1;

        constexpr size_t blockFrames = 480;
        constexpr size_t targetFrames = rate * 10;

        AlsaCapture capture(
            device,
            rate,
            channels
        );

        std::vector<int16_t> buffer(
            blockFrames * channels
        );

        std::ofstream file(
            "audio.pcm",
            std::ios::binary
        );

        if (!file)
            throw std::runtime_error(
                "Open audio.pcm failed"
            );

        size_t totalFrames = 0;
        int failures = 0;

        const auto start =
            std::chrono::steady_clock::now();

        while (totalFrames < targetFrames)
        {
            size_t requestFrames = std::min(
                blockFrames,
                targetFrames - totalFrames
            );

            auto frames = capture.readFrames(
                buffer.data(),
                requestFrames
            );

            if (frames == 0)
            {
                if (++failures >= 5)
                    throw std::runtime_error(
                        "Too many audio failures"
                    );

                continue;
            }

            failures = 0;

            size_t bytes =
                static_cast<size_t>(frames)
                * channels
                * sizeof(int16_t);

            file.write(
                reinterpret_cast<const char*>(
                    buffer.data()
                ),
                bytes
            );

            if (!file)
                throw std::runtime_error(
                    "Write audio failed"
                );

            totalFrames += frames;
        }

        file.close();

        if (!file)
            throw std::runtime_error(
                "Close audio file failed"
            );

        double seconds =
            std::chrono::duration<double>(
                std::chrono::steady_clock::now()
                - start
            ).count();

        std::cout << "Captured frames: "
                  << totalFrames << '\n';

        std::cout << "Elapsed: "
                  << seconds << " s\n";

        std::cout << "Saved audio.pcm\n";
    }
    catch (const std::exception& e)
    {
        std::cerr << e.what() << '\n';
        return 1;
    }

    return 0;
}