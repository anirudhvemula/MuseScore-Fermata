// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "settings.h"

namespace mu::appshell::fermata {
inline muse::Settings::Key key(const std::string& name)
{
    return { "appshell", "fermata/" + name };
}

inline bool enabled()
{
    return muse::settings()->value(key("enabled")).toBool();
}

inline void setEnabled(bool value)
{
    muse::settings()->setSharedValue(key("enabled"), muse::Val(value));
}
}
