// SPDX-License-Identifier: GPL-3.0-only
#include <gtest/gtest.h>

#include "audio/engine/internal/audioengine.h"
#include "fermata/audiocapture.h"
#include "fermata/fermataaudiomodule.h"
#include "modularity/ioc.h"

using namespace mu::fermata;
using namespace muse::audio;

TEST(FermataAudio, RegisteredEngineCapturesRenderedFramesOnly)
{
    // Exercise the real mixer without opening a device or starting RPC.
    FermataAudioModule module;
    module.registerExports();
    auto* ioc = muse::modularity::globalIoc();
    auto audio = ioc->resolve<engine::IAudioEngine>("fermata_audio_tests");
    auto capture = ioc->resolve<FermataAudioCapture>("fermata_audio_tests");
    ASSERT_NE(dynamic_cast<engine::AudioEngine*>(audio.get()), nullptr);
    ASSERT_TRUE(capture);
    auto reader = capture->buffer.subscribe();
    ASSERT_TRUE(reader);

    OutputSpec spec;
    spec.sampleRate = 48000;
    spec.audioChannelCount = 2;
    spec.samplesPerChannel = 64;
    ASSERT_TRUE(audio->init(spec));
    std::array<float, 128> samples;
    samples.fill(1.0f);
    EXPECT_EQ(audio->process(samples.data(), 64), 64u);
    VisualizationBuffer::Packet packet;
    ASSERT_TRUE(reader->pop(packet));
    EXPECT_EQ(packet.frames, 64u);
    EXPECT_EQ(packet.sampleRate, 48000);
    EXPECT_EQ(packet.left[0], 0.0f);
    EXPECT_EQ(packet.right[63], 0.0f);
    EXPECT_FALSE(reader->pop(packet));

    spec.sampleRate = 44100;
    spec.audioChannelCount = 1;
    audio->setOutputSpec(spec);
    EXPECT_EQ(audio->process(samples.data(), 64), 64u);
    ASSERT_TRUE(reader->pop(packet));
    EXPECT_EQ(packet.sampleRate, 44100);
    EXPECT_EQ(packet.left[63], packet.right[63]);

    audio->deinit();
    EXPECT_EQ(audio->process(samples.data(), 64), 0u);
    EXPECT_FALSE(reader->pop(packet));

    spec.sampleRate = 96000;
    spec.audioChannelCount = 2;
    ASSERT_TRUE(audio->init(spec));
    EXPECT_EQ(audio->process(samples.data(), 64), 64u);
    ASSERT_TRUE(reader->pop(packet));
    EXPECT_EQ(packet.sampleRate, 96000);
    audio->deinit();
}
