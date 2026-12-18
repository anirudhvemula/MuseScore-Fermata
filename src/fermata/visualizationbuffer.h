// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <memory>
#include <cstdint>

namespace mu::fermata {
// The producer only tries the registry once. A busy registry or a full
// single-producer/single-consumer queue drops visualization data, never audio.
class VisualizationBuffer
{
    struct Registry;
    struct Queue;

public:
    static constexpr size_t PACKET_FRAMES = 256;
    struct Packet {
        std::array<float, PACKET_FRAMES> left {};
        std::array<float, PACKET_FRAMES> right {};
        uint64_t firstFrame = 0;
        uint64_t generation = 0;
        size_t channels = 0;
        size_t frames = 0;
        double sampleRate = 0.0;
    };

    class Reader
    {
    public:
        ~Reader();
        bool pop(Packet& packet) noexcept;
        // Invalidate queued audio on seek without stopping the analysis worker.
        void reset() noexcept;
        uint64_t generation() const noexcept;

    private:
        friend class VisualizationBuffer;
        explicit Reader(std::shared_ptr<Registry> registry);
        std::shared_ptr<Registry> m_registry;
        std::unique_ptr<Queue> m_queue;
    };

    VisualizationBuffer();
    std::unique_ptr<Reader> subscribe();
    void formatChanged() noexcept;
    void push(const float* input, size_t frames, size_t channels, double sampleRate) noexcept;

private:
    std::shared_ptr<Registry> m_registry;
};
}
