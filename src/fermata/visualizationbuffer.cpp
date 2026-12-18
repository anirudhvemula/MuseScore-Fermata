// SPDX-License-Identifier: GPL-3.0-only
#include "visualizationbuffer.h"

#include <algorithm>
#include <thread>
#include <utility>

using namespace mu::fermata;

struct VisualizationBuffer::Queue {
    static constexpr size_t CAPACITY = 128;
    std::array<Packet, CAPACITY> packets {};
    std::atomic<size_t> write { 0 };
    std::atomic<size_t> read { 0 };
    std::atomic<uint64_t> generation { 0 };
};

struct VisualizationBuffer::Registry {
    std::array<Queue*, 32> queues {};
    std::atomic_flag busy = ATOMIC_FLAG_INIT;
    std::atomic<size_t> count { 0 };
    // Reserve timeline positions even when a push or part of it is dropped.
    std::atomic<uint64_t> frame { 0 };

    // Only subscription changes can wait. Neither allocation nor queue
    // destruction takes place while the registry is held.
    void lockForUpdate()
    {
        while (busy.test_and_set(std::memory_order_acquire)) {
            std::this_thread::yield();
        }
    }
};

VisualizationBuffer::VisualizationBuffer()
    : m_registry(std::make_shared<Registry>())
{
}

VisualizationBuffer::Reader::Reader(std::shared_ptr<Registry> registry)
    : m_registry(std::move(registry)), m_queue(std::make_unique<Queue>())
{
}

std::unique_ptr<VisualizationBuffer::Reader> VisualizationBuffer::subscribe()
{
    auto reader = std::unique_ptr<Reader>(new Reader(m_registry));
    auto& registry = *m_registry;
    registry.lockForUpdate();
    auto slot = std::find(registry.queues.begin(), registry.queues.end(), nullptr);
    const bool available = slot != registry.queues.end();
    if (available) {
        *slot = reader->m_queue.get();
        ++registry.count;
    }
    registry.busy.clear(std::memory_order_release);
    if (!available) {
        return {};
    }
    return reader;
}

VisualizationBuffer::Reader::~Reader()
{
    auto& registry = *m_registry;
    registry.lockForUpdate();
    auto slot = std::find(registry.queues.begin(), registry.queues.end(), m_queue.get());
    if (slot != registry.queues.end()) {
        *slot = nullptr;
        --registry.count;
    }
    registry.busy.clear(std::memory_order_release);
}

void VisualizationBuffer::Reader::reset() noexcept
{
    ++m_queue->generation;
}

uint64_t VisualizationBuffer::Reader::generation() const noexcept
{
    return m_queue->generation.load();
}

void VisualizationBuffer::formatChanged() noexcept
{
    // A gap also identifies a rapid switch back to the previous format.
    ++m_registry->frame;
}

void VisualizationBuffer::push(const float* input, size_t frames, size_t channels, double sampleRate) noexcept
{
    auto& registry = *m_registry;
    const uint64_t firstFrame = registry.frame.fetch_add(frames, std::memory_order_relaxed);
    if (!input || !channels || !registry.count.load(std::memory_order_relaxed)
        || registry.busy.test_and_set(std::memory_order_acquire)) {
        return;
    }

    for (Queue* queue : registry.queues) {
        if (!queue) {
            continue;
        }
        const auto generation = queue->generation.load();
        for (size_t offset = 0; offset < frames; offset += PACKET_FRAMES) {
            const size_t write = queue->write.load(std::memory_order_relaxed);
            const size_t next = (write + 1) % Queue::CAPACITY;
            if (next == queue->read.load(std::memory_order_acquire)) {
                break;
            }
            Packet& packet = queue->packets[write];
            packet.firstFrame = firstFrame + offset;
            packet.generation = generation;
            packet.channels = channels;
            packet.frames = std::min(PACKET_FRAMES, frames - offset);
            packet.sampleRate = sampleRate;
            for (size_t i = 0; i < packet.frames; ++i) {
                packet.left[i] = input[(offset + i) * channels];
                packet.right[i] = input[(offset + i) * channels + (channels > 1 ? 1 : 0)];
            }
            queue->write.store(next, std::memory_order_release);
        }
    }
    registry.busy.clear(std::memory_order_release);
}

bool VisualizationBuffer::Reader::pop(Packet& packet) noexcept
{
    const size_t read = m_queue->read.load(std::memory_order_relaxed);
    if (read == m_queue->write.load(std::memory_order_acquire)) {
        return false;
    }
    packet = m_queue->packets[read];
    m_queue->read.store((read + 1) % Queue::CAPACITY, std::memory_order_release);
    return true;
}
