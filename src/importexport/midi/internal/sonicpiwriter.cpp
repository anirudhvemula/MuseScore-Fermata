// SPDX-License-Identifier: GPL-3.0-only
#include "sonicpiwriter.h"
#include "fermata/sonicpiscore.h"

using namespace mu::iex::midi;
using namespace muse;

Ret SonicPiWriter::writeSync(notation::INotationPtr notation, io::IODevice& device, const Options&)
{
    if (!notation) { return make_ret(Ret::Code::UnknownError); }
    const auto script = fermata::SonicPiGenerator::generate(fermata::sonicPiNotes(notation), notation->workTitle().toStdString(),
                                                          fermata::SonicPiGenerator::LineMap::Omit);
    if (script.code.empty()) {
        return make_ret(Ret::Code::NotSupported);
    }
    const size_t written = device.write(reinterpret_cast<const uint8_t*>(script.code.data()), script.code.size());
    return written == script.code.size() && !device.hasError()
           ? make_ret(Ret::Code::Ok) : make_ret(Ret::Code::InternalError);
}

Ret SonicPiWriter::writeListSync(const notation::INotationPtrList&, io::IODevice&, const Options&)
{
    return make_ret(Ret::Code::NotSupported);
}
