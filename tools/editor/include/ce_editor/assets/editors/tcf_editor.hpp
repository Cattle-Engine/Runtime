#pragma once

#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "ce_editor/assets/asset_editor_manager.hpp"
#include <imgui.h>

#include "ce_common/tcf.hpp"
#include "ce_editor/editor.hpp"

namespace CE::Editor::Assets {

    // One entry of the archive tree. Paths are archive-relative, '/'-separated,
    // no leading slash ("" is the root and never stored as a node).
    struct TCFNode {
        std::string path;
        bool is_dir = false;
        int64_t modified = 0; // unix ms
        std::shared_ptr<const std::vector<uint8_t>> data; // null for directories; shared so undo never copies bytes
    };

    struct TCFState {
        std::vector<TCFNode> nodes;
        uint64_t revision = 0; // bumped by every Execute()/Undo()
    };

    struct TCFPick {
        std::string target_dir;
        std::vector<std::string> paths;
        bool folder = false;
    };

    // SDL dialogs call back from arbitrary threads; results are parked here and
    // consumed on the UI thread in Draw().
    struct TCFDialogQueue {
        std::mutex mutex;
        std::vector<TCFPick> picks;
        std::vector<std::string> errors;
    };

    struct TCFTree {
        std::vector<size_t> roots;
        std::vector<std::vector<size_t>> kids; // per node index
        std::vector<int> parent;               // per node index, -1 = root
        std::unordered_map<std::string, size_t> by_path;
    };

    struct TCFViewState {
        ImGuiTextFilter filter;
        std::string target_dir; // where toolbar "Add ..." buttons put things ("" = root)

        // rename / new-folder popups
        std::string popup_path; // node being renamed, or parent dir for new folder
        std::string popup_buf;
        bool open_rename = false;
        bool open_new_folder = false;
        bool focus_popup = false;
    };

    class TCFEditor : public IAssetEditor{
    public:
        explicit TCFEditor(EditorInstance& instance)
            : IAssetEditor(instance),
            mEditorInstance(instance) {}

        void Open(std::string_view vfs_path) override;
        void Close() override;
        void Save() override;
        void Draw() override;
        bool HasUnsavedChanges() const override { return mDirty; }

        bool IsOpen() const { return mWindowOpen; }
        std::string GetWindowName() override; 
    private:
        void ShowAddDialog(const std::string& target_dir, bool folder);
        void ShowExportDialog(const TCFNode& node);
        void ResetViewState();

        EditorInstance& mEditorInstance;

        // bool mWindowOpen = true;
        bool mDirty = false;
        std::string mTCFPath;

        std::shared_ptr<TCFState> mState;
        uint64_t mSavedHash = 0;
        uint64_t mCheckedRevision = 0;

        TCFTree mTree;
        uint64_t mTreeRevision = 0;
        bool mTreeValid = false;

        // Not stored in the archive format, so it's an editor setting applied on Save.
        CECommon::TCF::TCFArchive::CompressionType mCompression = CECommon::TCF::TCFArchive::CompressionType::Zstd;

        TCFViewState mView;
        std::shared_ptr<TCFDialogQueue> mDialogs = std::make_shared<TCFDialogQueue>();
    };

} // namespace CE::Editor::Assets
