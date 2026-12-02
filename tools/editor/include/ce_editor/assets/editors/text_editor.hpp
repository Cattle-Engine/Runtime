#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <utility>

#include <TextEditor.h> 

#include "ce_editor/editor.hpp"
#include "ce_editor/assets/asset_editor_manager.hpp"
#include "ce_editor/undoredo_system.hpp"
#include "ce_runtime/common/fs/ifile_stream.hpp"

namespace CE::Editor::Assets {
    struct TextEditorViewState {
        std::string find_text;
        std::string replace_text;

        bool show_find = false;
        bool show_replace = false;
        bool read_only = false;
        bool show_whitespace = false;
        bool syntax_highlighting = true;
    };

    class TextEditCommand final : public ICommand {
        public:
            TextEditCommand(
                std::shared_ptr<std::string> document,
                std::string before,
                std::string after
            )
                : mDocument(std::move(document)),
                mBefore(std::move(before)),
                mAfter(std::move(after)) {}

            void Execute() override {
                *mDocument = mAfter;
            }

            void Undo() override {
                *mDocument = mBefore;
            }

        private:
            std::shared_ptr<std::string> mDocument;
            std::string mBefore;
            std::string mAfter;
    };

    class TextAssetEditor final : public IAssetEditor {
        public:
            explicit TextAssetEditor(EditorInstance& instance)
                : IAssetEditor(instance),
                mEditorInstance(instance) {
                InitializeEditor();
            }

            std::string GetWindowName() override;

            void Open(std::string_view vfs_path) override;
            void Close() override;
            void Save() override;
            void Draw() override;

            bool HasUnsavedChanges() const override {
                return mDirty;
            }

        private:
            void InitializeEditor();
            void SetLanguageFromPath(std::string_view path);

            void DrawToolbar();
            void DrawFindReplace();
            void DrawStatusBar();

            void HandleKeyboardShortcuts();
            void FindNext();
            void ReplaceAll();

            // Text exactly as the widget holds it (round-trips with SetText).
            std::string GetEditorText() const;

            void UpdateDirtyState();

            EditorInstance& mEditorInstance;

            TextEditor mTextEditor;

            std::shared_ptr<std::string> mDocument;
            std::shared_ptr<std::string> mSavedDocument;

            // Snapshot used to distinguish project-level undo/redo changes
            // from edits made by mTextEditor during Render().
            std::string mLastSyncedDocument;

            TextEditorViewState mView;

            std::string mTextPath;
            bool mDirty = false;
            bool mDocumentLoaded = false;
    };
}
