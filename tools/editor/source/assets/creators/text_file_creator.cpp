#include "ce_editor/assets/creators/text_file_creator.hpp"

namespace CE::Editor::Assets {
    TextFileCreator::TextFileCreator(Common::FS::VFS::VFS& vfs) : mVFS(vfs) {}

    Status TextFileCreator::Create(std::string_view vfs_path) {
        if (mVFS.FileExists(vfs_path)) return Error {
            .message = "File to create already exists!",
            .context = "TextFileCreator::Create",
        };

        if (!mVFS.CreateFile(vfs_path)) return Error {
            .message = "Failed to create file",
            .context = "TextFileCreator::Create",
        };

        return {};
    }

    std::string_view TextFileCreator::GetName() const  {
        return "Text File";
    }

    std::string_view TextFileCreator::GetExtension() const {
        return ".txt";
    }
}