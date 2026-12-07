#include <algorithm>
#include <cctype>
#include <exception>
#include <iterator>
#include <memory>
#include <string>
#include <utility>

#include <imgui.h>
#include <imgui_stdlib.h>

#include "ce_editor/assets/editors/text_editor.hpp"
#include "ce_editor/editor.hpp"
#include "ce_editor/ui/layout.hpp"
#include "ce_editor/undoredo_system.hpp"

#include "ce_runtime/common/fs/file_provider.hpp"
#include "ce_runtime/common/fs/ifile_stream.hpp"

namespace CE::Editor::Assets {
    namespace {
        constexpr int kTabSize = 4; // must match SetTabSize() below

        bool IsKeyPressed(ImGuiKey key) {
            return ImGui::IsKeyPressed(key, false);
        }


        void ToolbarSeparator() {
            ImGui::SameLine();
            ImGui::TextDisabled("|");
            ImGui::SameLine();
        }

        bool IsUtf8Continuation(char c) {
            return (static_cast<unsigned char>(c) & 0xC0) == 0x80;
        }

        std::string ToLower(std::string_view value) {
            std::string result(value);

            std::transform(
                result.begin(),
                result.end(),
                result.begin(),
                [](unsigned char c) {
                    return static_cast<char>(std::tolower(c));
                }
            );

            return result;
        }

        // Byte offset -> widget document position. UTF-8 sequences count
        // as one glyph, matching TextEditor::DocPos.
        TextEditor::DocPos GetCoordinates(
            const std::string& text,
            size_t offset
        ) {
            TextEditor::DocPos result{};

            offset = std::min(offset, text.size());

            for (size_t i = 0; i < offset; ++i) {
                const char c = text[i];

                if (c == '\n') {
                    ++result.line;
                    result.index = 0;
                } else if (!IsUtf8Continuation(c)) {
                    ++result.index;
                }
            }

            return result;
        }

        // Widget coordinates -> byte offset (inverse of the above).
        size_t GetOffset(
            const std::string& text,
            const TextEditor::DocPos& coords
        ) {
            size_t offset = 0;
            int line = 0;

            while (offset < text.size() && line < static_cast<int>(coords.line)) {
                if (text[offset] == '\n')
                    ++line;
                ++offset;
            }

            int column = 0;

            while (offset < text.size() &&
                   text[offset] != '\n' &&
                   column < static_cast<int>(coords.index)) {
                ++offset;
                ++column;
                while (offset < text.size() &&
                       IsUtf8Continuation(text[offset])) {
                    ++offset;
                }
            }

            return offset;
        }
    }

    void TextAssetEditor::InitializeEditor() {
        mTextEditor.SetPalette(TextEditor::GetDarkPalette());
        mTextEditor.SetTabSize(kTabSize);
        mTextEditor.SetShowWhitespacesEnabled(false);
        mTextEditor.SetCaretsVisible(true);
        mTextEditor.ResetKeyMappings();
        auto key_mappings = mTextEditor.GetKeyMappings();
        key_mappings.deleteMapping(ImGuiMod_Ctrl | ImGuiKey_Z);
        key_mappings.deleteMapping(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_Z);
        key_mappings.deleteMapping(ImGuiMod_Ctrl | ImGuiKey_Y);
        mTextEditor.SetKeyMappings(key_mappings);
        ImGui::GetIO().ConfigInputTextCursorBlink = true;

        mTextEditor.SetLanguage(TextEditor::LookupLanguage("C++"));

        mTextEditor.SetText("");
    }

    std::string TextAssetEditor::GetEditorText() const {
        return mTextEditor.GetText();
    }

    void TextAssetEditor::SetLanguageFromPath(std::string_view path) {
        // Ignore dots that belong to directory names.
        const size_t slash = path.find_last_of("/\\");
        const size_t dot = path.find_last_of('.');

        std::string extension;
        if (dot != std::string_view::npos &&
            (slash == std::string_view::npos || dot > slash)) {
            extension = ToLower(path.substr(dot));
        }

        if (extension == ".cpp" ||
            extension == ".cc" ||
            extension == ".cxx" ||
            extension == ".hpp" ||
            extension == ".hh" ||
            extension == ".hxx" ||
            extension == ".h" ||
            extension == ".c") {
            mTextEditor.SetLanguage(TextEditor::LookupLanguage("C++"));
        } else if (extension == ".glsl" ||
                   extension == ".vert" ||
                   extension == ".frag") {
            mTextEditor.SetLanguage(TextEditor::LookupLanguage("GLSL"));
        } else if (extension == ".lua") {
            mTextEditor.SetLanguage(TextEditor::LookupLanguage("Lua"));
        } else if (extension == ".sql") {
            mTextEditor.SetLanguage(TextEditor::LookupLanguage("SQL"));
        } else if (extension == ".hlsl") {
            mTextEditor.SetLanguage(TextEditor::LookupLanguage("HLSL"));
        } else {
            mTextEditor.SetLanguage(nullptr);
        }

        if (!mView.syntax_highlighting)
            mTextEditor.SetLanguage(nullptr);
    }

    std::string TextAssetEditor::GetWindowName() {
        std::string name = mTextPath.empty()
            ? "Text Editor - No file loaded"
            : "Text Editor - " + mTextPath;

        if (mDirty)
            name += '*';

        name += "###TextEditor_";
        name += mTextPath;

        return name;
    }

    void TextAssetEditor::Open(std::string_view vfs_path) {
        auto& vfs = mEditorInstance.GetVFS();

        if (!vfs.FileExists(vfs_path)) {
            ShowEditorErrorBox(
                "Text file does not exist: " + std::string(vfs_path)
            );
            mWindowOpen = false;
            return;
        }

        auto file = vfs.OpenFile(vfs_path);

        if (!file) {
            ShowEditorErrorBox(
                "Failed to open text file: " + std::string(vfs_path)
            );
            mWindowOpen = false;
            return;
        }

        auto stream = std::make_unique<Common::FS::VFS::IStream>(
            std::move(file)
        );

        try {
            std::string contents {
                std::istreambuf_iterator<char>(*stream),
                std::istreambuf_iterator<char>()
            };

            // Normalize Windows line endings.
            contents.erase(
                std::remove(contents.begin(), contents.end(), '\r'),
                contents.end()
            );

            mDocument = std::make_shared<std::string>(
                std::move(contents)
            );

            mSavedDocument = std::make_shared<std::string>(
                *mDocument
            );

            mTextPath = std::string(vfs_path);
            mWindowOpen = true;
            mDocumentLoaded = true;
            mDirty = false;

            mTextEditor.SetText(*mDocument);
            mTextEditor.SetFocus();
            mLastSyncedDocument = *mDocument;

            SetLanguageFromPath(mTextPath);

            mTextEditor.SetReadOnlyEnabled(mView.read_only);
            mTextEditor.SetShowWhitespacesEnabled(mView.show_whitespace);

            mView.find_text.clear();
            mView.replace_text.clear();
            mView.show_find = false;
            mView.show_replace = false;
        } catch (const std::exception& e) {
            ShowEditorErrorBox(
                "Failed to read text file: " + std::string(e.what())
            );

            mWindowOpen = false;
            mDocumentLoaded = false;
        }
    }

    void TextAssetEditor::Close() {
        mWindowOpen = false;
        mDocumentLoaded = false;

        mTextPath.clear();

        mDocument.reset();
        mSavedDocument.reset();
        mLastSyncedDocument.clear();

        mDirty = false;

        mTextEditor.SetText("");
    }

    void TextAssetEditor::Save() {
        if (!mEditorInstance.ProjectLoaded() ||
            mTextPath.empty() ||
            !mDocumentLoaded ||
            !mDocument) {
            return;
        }

        auto file = mEditorInstance.GetVFS().OpenFile(
            mTextPath,
            Common::FS::VFS::OpenFlags::Write
        );

        if (!file) {
            ShowEditorErrorBox(
                "Failed to save text file: " + mTextPath
            );
            return;
        }

        try {
            auto stream = Common::FS::VFS::IOStream(
                std::move(file)
            );

            stream.write(
                mDocument->data(),
                static_cast<std::streamsize>(mDocument->size())
            );

            if (!stream.good()) {
                ShowEditorErrorBox(
                    "An error occurred while writing: " + mTextPath
                );
                return;
            }

            stream.flush();

            mSavedDocument = std::make_shared<std::string>(
                *mDocument
            );

            mDirty = false;
        } catch (const std::exception& e) {
            ShowEditorErrorBox(
                "Failed to save text file: " + std::string(e.what())
            );
        }
    }

    void TextAssetEditor::UpdateDirtyState() {
        mDirty = !mSavedDocument ||
                 !mDocument ||
                 (*mDocument != *mSavedDocument);
    }

    void TextAssetEditor::HandleKeyboardShortcuts() {
        if (!ImGui::IsWindowFocused(
                ImGuiFocusedFlags_RootAndChildWindows)) {
            return;
        }

        const ImGuiIO& io = ImGui::GetIO();

        if (io.KeyCtrl && IsKeyPressed(ImGuiKey_S)) {
            Save();
        }

        if (io.KeyCtrl && IsKeyPressed(ImGuiKey_F)) {
            mView.show_find = !mView.show_find;
            mView.show_replace = false;
        }

        if (io.KeyCtrl && IsKeyPressed(ImGuiKey_H)) {
            mView.show_replace = !mView.show_replace;
            mView.show_find = true;
        }

        if (IsKeyPressed(ImGuiKey_Escape)) {
            if (mView.show_replace || mView.show_find) {
                mView.show_find = false;
                mView.show_replace = false;
            }
        }
    }

    void TextAssetEditor::DrawToolbar(UndoRedoSystem& undo_redo) {
        if (ImGui::Button("Save")) {
            Save();
        }

        ImGui::SameLine();

        if (ImGui::Button("Undo")) {
            undo_redo.Undo();
        }

        ImGui::SameLine();

        if (ImGui::Button("Redo")) {
            undo_redo.Redo();
        }

        ToolbarSeparator();

        if (ImGui::Button("Find")) {
            mView.show_find = !mView.show_find;
            mView.show_replace = false;
        }

        ImGui::SameLine();

        if (ImGui::Button("Replace")) {
            mView.show_find = true;
            mView.show_replace = !mView.show_replace;
        }

        ToolbarSeparator();

        if (ImGui::Checkbox("Read only", &mView.read_only)) {
            mTextEditor.SetReadOnlyEnabled(mView.read_only);
        }

        ImGui::SameLine();

        if (ImGui::Checkbox("Whitespace", &mView.show_whitespace)) {
            mTextEditor.SetShowWhitespacesEnabled(mView.show_whitespace);
        }

        ImGui::SameLine();

        if (ImGui::Checkbox("Highlighting", &mView.syntax_highlighting)) {
            if (mView.syntax_highlighting)
                SetLanguageFromPath(mTextPath);
            else
                mTextEditor.SetLanguage(nullptr);
        }
    }

    void TextAssetEditor::FindNext() {
        if (mView.find_text.empty())
            return;

        const std::string text = GetEditorText();

        const size_t start = GetOffset(
            text,
            mTextEditor.GetMainCursorPosition()
        );

        size_t found = text.find(mView.find_text, start);

        if (found == std::string::npos)
            found = text.find(mView.find_text); // wrap around

        if (found == std::string::npos)
            return;

        const auto sel_start = GetCoordinates(text, found);
        const auto sel_end = GetCoordinates(
            text,
            found + mView.find_text.size()
        );

        mTextEditor.SelectRegion(sel_start, sel_end);
        mTextEditor.SetCursor(sel_end);
    }

    void TextAssetEditor::DrawFindReplace() {
        if (!mView.show_find)
            return;

        ImGui::Separator();

        ImGui::SetNextItemWidth(220.0f);
        const bool enter_pressed = ImGui::InputTextWithHint(
            "##find",
            "Find...",
            &mView.find_text,
            ImGuiInputTextFlags_EnterReturnsTrue
        );

        ImGui::SameLine();

        if (ImGui::Button("Find next") || enter_pressed) {
            FindNext();
        }

        if (mView.show_replace) {
            ImGui::SetNextItemWidth(220.0f);
            ImGui::InputTextWithHint(
                "##replace",
                "Replace with...",
                &mView.replace_text
            );

            ImGui::SameLine();

            if (ImGui::Button("Replace all")) {
                ReplaceAll();
            }
        }

        ImGui::SameLine();

        if (ImGui::Button("Close")) {
            mView.show_find = false;
            mView.show_replace = false;
        }

        ImGui::Separator();
    }

    void TextAssetEditor::ReplaceAll() {
        if (mView.find_text.empty() ||
            mView.find_text == mView.replace_text ||
            mView.read_only ||
            !mDocument) {
            return;
        }

        const std::string before = *mDocument;
        std::string after = before;

        size_t position = 0;
        size_t replacements = 0;

        while ((position = after.find(
                    mView.find_text,
                    position
                )) != std::string::npos) {
            after.replace(
                position,
                mView.find_text.size(),
                mView.replace_text
            );

            position += mView.replace_text.size();
            ++replacements;
        }

        if (replacements == 0)
            return;

        auto project = mEditorInstance.GetProject();

        if (!project)
            return;

        project->GetUndoRedoSys().ExecuteCommand<TextEditCommand>(
            mDocument,
            before,
            after
        );

        mTextEditor.SetText(*mDocument);
        mLastSyncedDocument = *mDocument;
        UpdateDirtyState();
    }

    void TextAssetEditor::SyncEditorText() {
        const auto cursor = mTextEditor.GetMainCursorPosition();
        const auto selection_start = mTextEditor.GetMainCursorSelection().start;
        const auto selection_end = mTextEditor.GetMainCursorSelection().end;

        mTextEditor.SetText(*mDocument);

        const auto text = *mDocument;

        const auto clamp_position = [&](TextEditor::DocPos pos) {
            pos.line = std::min(pos.line, mTextEditor.GetLineCount() - 1);

            const auto line = mTextEditor.GetLineText(pos.line);
            pos.index = std::min(pos.index, line.size());

            return pos;
        };

        mTextEditor.SetCursor(clamp_position(cursor));
        mTextEditor.SelectRegion(
            clamp_position(selection_start),
            clamp_position(selection_end)
        );

        mLastSyncedDocument = text;
    }

    void TextAssetEditor::DrawStatusBar() {
        const auto cursor = mTextEditor.GetMainCursorPosition();

        ImGui::Separator();

        ImGui::TextDisabled(
            "Ln %d, Col %d",
            static_cast<int>(cursor.line + 1),
            static_cast<int>(cursor.index + 1)
        );

        ImGui::SameLine();

        ImGui::TextDisabled(
            "| %d lines",
            static_cast<int>(mTextEditor.GetLineCount())
        );

        ImGui::SameLine();

        ImGui::TextDisabled(
            "| UTF-8"
        );

        ImGui::SameLine();

        ImGui::TextDisabled(
            "| %s",
            mTextEditor.IsOverwriteEnabled() ? "OVR" : "INS"
        );

        ImGui::SameLine();

        ImGui::TextDisabled(
            "| %s",
            mView.read_only ? "Read only" : "Editable"
        );

        ImGui::SameLine();

        if (mDirty) {
            ImGui::TextColored(
                ImVec4(1.0f, 0.75f, 0.25f, 1.0f),
                "Modified"
            );
        } else {
            ImGui::TextDisabled("Saved");
        }
    }

    void TextAssetEditor::Draw() {
        if (!mWindowOpen)
            return;

        const std::string name = GetWindowName();

        mEditorInstance.GetUILayout().DockWindow(
            name.c_str(),
            UI::DockPosition::Center
        );

        ImGui::SetNextWindowSize(
            ImVec2(900.0f, 650.0f),
            ImGuiCond_FirstUseEver
        );

        bool window_open = true;
        const bool visible = ImGui::Begin(name.c_str(), &window_open);

        if (!window_open) {
            mCloseRequested = true;
        }

        if (!visible) {
            ImGui::End();
            return;
        }

        if (ImGui::IsWindowFocused(
                ImGuiFocusedFlags_RootAndChildWindows)) {
            mEditorInstance.GetAssetEditorManager().SetLastFocusedEditor(this);
        }

        auto project = mEditorInstance.GetProject();

        if (!project) {
            ImGui::TextDisabled("No Project loaded");
            ImGui::End();
            return;
        }

        if (!mDocumentLoaded || !mDocument) {
            ImGui::TextDisabled("No text file loaded");
            ImGui::End();
            return;
        }

        const bool modal_pending =
            mEditorInstance.GetAssetEditorManager().HasPendingClose();

        if (!modal_pending && ImGui::IsWindowAppearing()) {
            mTextEditor.SetFocus();
        }

        HandleKeyboardShortcuts();
        if (*mDocument != mLastSyncedDocument) {
            SyncEditorText();
        }
        auto& undo_redo = project->GetUndoRedoSys();
        DrawToolbar(undo_redo);

        if (*mDocument != mLastSyncedDocument) {
            SyncEditorText();
        }
        DrawFindReplace();

        ImGui::Separator();

        const float status_height =
            ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.y;

        ImVec2 editor_size = ImGui::GetContentRegionAvail();
        editor_size.y = std::max(
            50.0f,
            editor_size.y - status_height
        );

        const ImVec2 editor_pos = ImGui::GetCursorScreenPos();
        const ImVec2 editor_end(
            editor_pos.x + editor_size.x,
            editor_pos.y + editor_size.y
        );

        if (!modal_pending &&
            ImGui::IsMouseClicked(ImGuiMouseButton_Left) &&
            ImGui::IsMouseHoveringRect(editor_pos, editor_end)) {
            mTextEditor.SetFocus();
        }

        mTextEditor.Render(
            "##text_editor",
            editor_size,
            ImGuiChildFlags_None
        );


        const std::string after = GetEditorText();
        if (after != *mDocument) {
            std::string before = *mDocument;

            project->GetUndoRedoSys().ExecuteCommand<TextEditCommand>(
                mDocument,
                std::move(before),
                after
            );

            mLastSyncedDocument = *mDocument;
        }

        UpdateDirtyState();

        DrawStatusBar();

        ImGui::End();
    }
}
