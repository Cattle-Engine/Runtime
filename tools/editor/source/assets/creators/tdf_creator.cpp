#include "ce_editor/assets/creators/tdf_creator.hpp"
#include "ce_common/tdf.hpp"
#include "ce_common/tracelog.hpp"

namespace CE::Editor::Assets {
    Status TDFCreator::Create(std::string_view vfs_path) {
        auto& vfs = mInstance.GetVFS();

        if (vfs_path.empty()) {
            return Error {
                .message = "VFS path cannot be empty",
                .context = "TDFCreator::Create",
            };
        }

        if (vfs.FileExists(vfs_path)) {
            return Error {
                .message = "Asset already exists",
                .context = "TDFCreator::Create",
            };
        }

        try {
            const CE::TDF root = CE::TDF::MakeObject();
            const CE::TDF::Bytes bytes = root.ToBytes();

            const std::string_view contents(
                reinterpret_cast<const char*>(bytes.data()),
                bytes.size()
            );

            if(!vfs.WriteFromString(vfs_path, contents)) {
                return Error {
                    .message = "Failed to write to VFS",
                    .context = "TDFCreator::Create",
                };
            }
        } catch (const std::exception& e) {
            CE_LOG(CECommon::LogLevel::Error, "Failed to create TDF asset '{}': {}", vfs_path, e.what());
            return Error {
                .message = e.what(),
                .context = "TDFCreator::Create",
            };
        }
        return {};
    }
}