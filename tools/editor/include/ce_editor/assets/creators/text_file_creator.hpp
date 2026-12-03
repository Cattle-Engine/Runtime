#pragma once

#include "ce_runtime/common/fs/vfs.hpp"
#include "ce_editor/assets/asset_creator_manager.hpp"

namespace CE::Editor::Assets {
    // creates an empty file, can be inherited and just override GetName and GetExtension
    class TextFileCreator : public IAssetCreator {
        public:
            TextFileCreator(Common::FS::VFS::VFS& vfs);

            Status Create(std::string_view vfs_path) override;

            std::string_view GetName() const override;
            std::string_view GetExtension() const override;
        private:
            Common::FS::VFS::VFS& mVFS;
    };
}