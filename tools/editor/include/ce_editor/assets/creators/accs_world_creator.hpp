#pragma once

#include "ce_editor/assets/asset_creator_manager.hpp"

#include "ce_runtime/accs/accs.hpp"

namespace CE::Editor::Assets {
    class ACCSWorldCreator : public IAssetCreator {
        public:
            // The Depdencies struct is needed due to saving the world context needing it...
            ACCSWorldCreator(ACCS::Dependencies& deps, Common::FS::VFS::VFS& vfs) :
                mDepdencies(deps), mVFS(vfs) {}

            std::string_view GetName() const override { return "ACCS World File"; }
            std::string_view GetExtension() const override { return ".cewrld"; }

            Status Create(std::string_view vfs_path) override;
        private:
            ACCS::Dependencies& mDepdencies;
            Common::FS::VFS::VFS& mVFS;
    };
}