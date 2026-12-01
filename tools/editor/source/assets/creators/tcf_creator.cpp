#include "ce_runtime/common/fs/file_provider.hpp"
#include "ce_runtime/common/fs/ifile_stream.hpp"
#include "ce_runtime/scripting/angelscript.hpp"

#include "ce_common/tcf.hpp"
#include "ce_common/tracelog.hpp"

#include "ce_editor/assets/creators/tcf_creator.hpp"
#include <exception>

namespace CE::Editor::Assets {
    Status TCFCreator::Create(std::string_view vfs_path) {
        auto& vfs = mInstance.GetVFS();

        if (vfs_path.empty()) {
            return Error {
                .message = "VFS path cannot be empty!",
                .context = "TCFCreator::Create",
            };
        }

        if (vfs.FileExists(vfs_path)) {
            return Error {
                .message = "Asset already exists!",
                .context = "TCFCreator::Create",
            };
        }

        try {
            auto file = vfs.OpenFile(
                vfs_path,
                Common::FS::VFS::OpenFlags::Read |
                Common::FS::VFS::OpenFlags::Write |
                Common::FS::VFS::OpenFlags::Create
            );

            if (!file) {
                throw std::runtime_error("VFS::OpenFile returned an invalid file");
            }

            auto stream = Common::FS::VFS::OStream(std::move(file));

            if (!stream) {
                throw std::runtime_error("OStream is not in a good state");
            }


            CE_LOG(CECommon::LogLevel::Debug, "Stream state before TCFWriter: {}", static_cast<int>(stream.rdstate()));

            CECommon::TCF::TCFWriter writer(stream);
            if (!writer.Finish()) {
                return Error {
                    .message = "Failed to create tcf",
                    .context = "TCFWriter::Finish",
                };
            }

            return {};
        } catch (const std::exception& e) {
            CE_LOG(CECommon::LogLevel::Error, "Failed to create TDF asset '{}': {}", vfs_path, e.what());
            return Error {
                .message = e.what(),
                .context = "TCFCreator::Create",
            };
        }

        return {};
    }
}