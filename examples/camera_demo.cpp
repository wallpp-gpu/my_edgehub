#include "media/V4L2Camera.h"

#include <iostream>
#include <fstream>
#include <vector>
#include <chrono>
#include <exception>

int main(int argc, char* argv[])
{
    try
    {
        const char* device =
            argc > 1 ? argv[1] : "/dev/video0";

        V4L2Camera camera(
            device,
            1280,
            720,
            30
        );

        std::vector<uint8_t> frame;

        int count = 0;

        int failures = 0;

        size_t totalBytes = 0;

        const auto start =
            std::chrono::steady_clock::now();

        while (count < 300)
        {
            if (!camera.captureFrame(frame))
            {
                std::cerr << "Capture timeout/error\n";

                if (++failures >= 5)
                {
                    throw std::runtime_error(
                        "Too many capture failures"
                    );
                }

                continue;
            }

            failures = 0;

            ++count;

            totalBytes += frame.size();

            if (count == 1)
            {
                std::ofstream file(
                    "frame.jpg",
                    std::ios::binary
                );

                file.write(
                    reinterpret_cast<const char*>(
                        frame.data()
                    ),
                    frame.size()
                );

                if (!file)
                {
                    throw std::runtime_error(
                        "Save frame failed"
                    );
                }

                std::cout
                    << "Saved frame.jpg\n";
            }

            if (count % 30 == 0)
            {
                std::cout
                    << "Frame: "
                    << count
                    << ", bytes: "
                    << frame.size()
                    << '\n';
            }
        }

        const double seconds =
            std::chrono::duration<double>(
                std::chrono::steady_clock::now()
                - start
            ).count();

        std::cout
            << "Average FPS: "
            << count / seconds
            << '\n';

        std::cout
            << "Data rate: "
            << totalBytes / seconds / 1000000.0
            << " MB/s\n";
    }
    catch (const std::exception& e)
    {
        std::cerr
            << e.what()
            << '\n';

        return 1;
    }

    return 0;
}