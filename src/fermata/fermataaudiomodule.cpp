// SPDX-License-Identifier: GPL-3.0-only
#include "fermataaudiomodule.h"

#include "audiocapture.h"
#include "audio/engine/internal/audioengine.h"
#include "modularity/ioc.h"

using namespace mu::fermata;
using namespace muse::audio;

namespace {
// Muse's EngineController also uses the concrete AudioEngine for RPC.
// Keep the upstream implementation and observe only frames it rendered.
class CaptureEngine final : public engine::AudioEngine
{
public:
    explicit CaptureEngine(const std::shared_ptr<FermataAudioCapture>& capture)
        : m_capture(capture) {}

    muse::Ret init(const OutputSpec& spec) override
    {
        auto ret = AudioEngine::init(spec);
        if (ret) {
            publishFormat();
        }
        return ret;
    }

    void deinit() override
    {
        m_format.store({});
        AudioEngine::deinit();
    }

    void setOutputSpec(const OutputSpec& spec) override
    {
        m_format.store({});
        AudioEngine::setOutputSpec(spec);
        publishFormat();
    }

    samples_t process(float* buffer, samples_t frames) override
    {
        const auto format = m_format.load();
        const auto rendered = AudioEngine::process(buffer, frames);
        if (rendered && format.channels) {
            // A device change can start as soon as the base process returns.
            // Never read the engine's mutable OutputSpec on the driver thread.
            const auto current = m_format.load();
            if (current.channels == format.channels && current.rate == format.rate) {
                m_capture->buffer.push(buffer, rendered, format.channels, format.rate);
            }
        }
        return rendered;
    }

private:
    struct Format {
        uint32_t channels;
        uint32_t rate;
    };
    static_assert(std::atomic<Format>::is_always_lock_free);

    void publishFormat()
    {
        m_capture->buffer.formatChanged();
        const auto spec = outputSpec();
        m_format.store({ spec.audioChannelCount, static_cast<uint32_t>(spec.sampleRate) });
    }

    std::atomic<Format> m_format { Format {} };
    std::shared_ptr<FermataAudioCapture> m_capture;
};
}

void FermataAudioModule::registerExports()
{
    AudioModule::registerExports();
    auto capture = std::make_shared<FermataAudioCapture>();
    // Service registration precedes import resolution and audio startup.
    // The base module still owns driver setup, RPC and engine shutdown.
    globalIoc()->unregister<engine::IAudioEngine>(moduleName());
    globalIoc()->registerExport<engine::IAudioEngine>(moduleName(), std::make_shared<CaptureEngine>(capture));
    globalIoc()->registerExport<FermataAudioCapture>(moduleName(), capture);
}

void FermataAudioModule::onDeinit()
{
    AudioModule::onDeinit();
    globalIoc()->unregister<FermataAudioCapture>(moduleName());
}
