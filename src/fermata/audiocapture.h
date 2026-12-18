// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "modularity/imoduleinterface.h"
#include "visualizationbuffer.h"

namespace mu::fermata {
// One master mix per desktop process, shared by all notation windows.
class FermataAudioCapture : MODULE_GLOBAL_INTERFACE
{
    INTERFACE_ID(FermataAudioCapture)
public:
    VisualizationBuffer buffer;
};
}
