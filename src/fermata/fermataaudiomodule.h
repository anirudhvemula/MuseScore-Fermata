// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "audio/main/audiomodule.h"

namespace mu::fermata {
class FermataAudioModule final : public muse::audio::AudioModule
{
public:
    void registerExports() override;
    void onDeinit() override;
};
}
