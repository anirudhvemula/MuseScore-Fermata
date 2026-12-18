// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "project/inotationwriter.h"

namespace mu::iex::midi {
class SonicPiWriter : public project::INotationWriter
{
public:
    std::vector<UnitType> supportedUnitTypes() const override { return { UnitType::PER_PART }; }
    bool supportsUnitType(UnitType type) const override { return type == UnitType::PER_PART; }
    muse::Ret writeSync(notation::INotationPtr notation, muse::io::IODevice& device,
                        const Options& options = Options()) override;
    muse::Ret writeListSync(const notation::INotationPtrList&, muse::io::IODevice&,
                            const Options& = Options()) override;
};
}
