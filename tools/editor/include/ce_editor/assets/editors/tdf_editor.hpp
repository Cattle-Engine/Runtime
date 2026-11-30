#pragma once

#include <memory>
#include <string>
#include <string_view>

#include "ce_editor/editor.hpp"
#include "ce_common/tdf.hpp"
#include "ce_editor/assets/asset_editor_manager.hpp"
#include "ce_runtime/common/fs/ifile_stream.hpp"

namespace CE::Editor::Assets {
    class TDFEditor final : public IAssetEditor {
    public:
    explicit TDFEditor(EditorInstance& instance)
        : IAssetEditor(instance),
        mEditorInstance(instance) {}

        std::string GetWindowName() override;

        void Open(std::string_view vfs_path) override;
        void Close() override;
        void Draw() override;

    private:
        EditorInstance& mEditorInstance;
        std::string mTDFPath;
        bool mWindowOpen = false;
        CE::TDF mRootNode;
        std::unique_ptr<Common::FS::VFS::IStream> mStream;
    };
}