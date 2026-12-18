// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QSaveFile>
#include "global/io/buffer.h"
#include "global/io/path.h"
#include "global/types/ret.h"

namespace mu::fermata {
// Ruby is synchronous and single-file. Finish generation before opening
// the destination, then commit without an in-place fallback.
template<typename Write>
muse::Ret writeScriptAtomically(const muse::io::path_t& path, Write write)
{
    auto buffer = muse::io::Buffer::opened(muse::io::IODevice::WriteOnly);
    const muse::Ret result = write(buffer);
    if (!result) {
        return result;
    }
    const auto& bytes = buffer.data();
    QSaveFile output(path.toQString());
    if (buffer.hasError() || !bytes.size() || !output.open(QIODevice::WriteOnly)
        || output.write(reinterpret_cast<const char*>(bytes.constData()), qint64(bytes.size())) != qint64(bytes.size())
        || !output.commit()) {
        return muse::make_ret(muse::Ret::Code::InternalError);
    }
    return result;
}
}
