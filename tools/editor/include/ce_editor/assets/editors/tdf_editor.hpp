#pragma once

#include <memory>
#include <string>
#include <string_view>

#include "ce_editor/editor.hpp"
#include "ce_common/tdf.hpp"
#include "ce_editor/assets/asset_editor_manager.hpp"
#include "ce_runtime/common/fs/ifile_stream.hpp"

namespace CE::Editor::Assets {
    struct ViewState {
        ImGuiTextFilter filter;
        int expand = 0; // +1 = expand all this frame, -1 = collapse all
    };


    class TDFEditor final : public IAssetEditor {
    public:
        explicit TDFEditor(EditorInstance& instance)
            : IAssetEditor(instance),
            mEditorInstance(instance) {}

        std::string GetWindowName() override;

        void Open(std::string_view vfs_path) override;
        void Close() override;
        void Save() override;
        void Draw() override;
        bool HasUnsavedChanges() const override { return mDirty; }

    private:
        EditorInstance& mEditorInstance;
        bool mDirty = false;
        std::shared_ptr<TDF> mSavedRootNode;
        std::string mTDFPath;
        ViewState mView;
        std::shared_ptr<CE::TDF> mRootNode;
    };
}
