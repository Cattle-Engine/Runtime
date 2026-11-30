#include "ce_editor/assets/creators/tdf_creator.hpp"
#include "ce_common/tdf.hpp"
#include "ce_common/tracelog.hpp"

namespace CE::Editor::Assets {
    bool TDFCreator::Create(std::string_view vfs_path) {
        auto& vfs = mInstance.GetVFS();

        if (vfs_path.empty() || vfs.FileExists(vfs_path)) {
            return false;
        }

        try {
            const CE::TDF root = CE::TDF::MakeObject();
            const CE::TDF::Bytes bytes = root.ToBytes();

            const std::string_view contents(
                reinterpret_cast<const char*>(bytes.data()),
                bytes.size()
            );

            return vfs.WriteFromString(vfs_path, contents);
        } catch (const std::exception& e) {
            CE_LOG(CECommon::LogLevel::Error, "Failed to create TDF asset '{}': {}", vfs_path, e.what());
            return false;
        }
    }
}