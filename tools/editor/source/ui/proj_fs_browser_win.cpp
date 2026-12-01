
#include "ce_common/tracelog.hpp"
#include "ce_editor/editor.hpp"
#include "ce_editor/ui/proj_fs_browser_win.hpp"
#include "ce_runtime/common/fs/os_fs/directory_file_provider.hpp"

#include <SDL3/SDL.h>

#include <imgui.h>
#include <imgui_stdlib.h>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <string>
#include <vector>

namespace CE::Editor::UI {
    static std::string PathToFileURL(const std::filesystem::path& path) {
        namespace fs = std::filesystem;

        const std::string generic_path = fs::absolute(path).lexically_normal().generic_string();

        constexpr char hex[] = "0123456789ABCDEF";

        std::string encoded;
        encoded.reserve(generic_path.size());

        for (unsigned char c : generic_path) {
            if (std::isalnum(c) ||
                c == '-' || c == '_' || c == '.' ||
                c == '~' || c == '/' || c == ':') {
                encoded += static_cast<char>(c);
            }
            else {
                encoded += '%';
                encoded += hex[c >> 4];
                encoded += hex[c & 0x0F];
            }
        }

#ifdef _WIN32
        return "file:///" + encoded;
#else
        return "file://" + encoded;
#endif
    }

    static bool OpenInFileExplorer(const std::filesystem::path& path) {
        const std::string url = PathToFileURL(path);
        return SDL_OpenURL(url.c_str());
    }

    void ProjectFSBrowser::SetRoot(std::string_view vfs_root) {
        mRoot = FSNode{};
        mRoot.vfs_path = std::string(vfs_root);
        mRoot.name = vfs_root.empty() ? "/" : std::string(vfs_root.substr(vfs_root.rfind('/') + 1));
        mRoot.is_directory = true;

        LoadDirectory(mRoot);
    }

    void ProjectFSBrowser::Refresh() {
        mRoot.is_loaded = false;
        mRoot.children.clear();

        LoadDirectory(mRoot);
    }

    void ProjectFSBrowser::LoadDirectory(FSNode& node) {
        if (node.is_loaded || !node.is_directory)
            return;

        node.children.clear();

        auto& vfs = mEditorInstance.GetVFS();
        const auto entries = vfs.ListDirectory(node.vfs_path);

        for (const auto& entry : entries) {
            FSNode child;

            child.vfs_path = node.vfs_path;

            if (!child.vfs_path.empty() && child.vfs_path.back() != '/')
                child.vfs_path += '/';

            child.vfs_path += entry.name;
            child.name = entry.name;
            child.is_directory = (entry.type == Common::FS::VFS::DirectoryContent::Type::Directory);

            node.children.push_back(std::move(child));
        }

        std::sort(
            node.children.begin(),
            node.children.end(),
            [](const FSNode& a, const FSNode& b) {
                if (a.is_directory != b.is_directory)
                    return a.is_directory > b.is_directory;

                return a.name < b.name;
            }
        );

        node.is_loaded = true;
    }

    void ProjectFSBrowser::DrawNode(FSNode& node) {
        ImGui::PushID(node.vfs_path.c_str());

        if (node.is_directory) {
            const bool open = ImGui::TreeNodeEx(
                node.name.c_str(),
                ImGuiTreeNodeFlags_OpenOnArrow |
                ImGuiTreeNodeFlags_OpenOnDoubleClick |
                ImGuiTreeNodeFlags_SpanAvailWidth
            );

            if (ImGui::BeginPopupContextItem("DirectoryContextMenu")) {
                if (ImGui::MenuItem("Refresh")) {
                    mPendingOperation = PendingOperation::Refresh;
                }

                if (ImGui::MenuItem("Open folder in explorer")) {
                    auto* mount = mEditorInstance.GetVFS().GetProvider(node.vfs_path);

                    auto* real_mount = dynamic_cast<
                        CE::Common::FS::OSFS::DirectoryFileProvider*
                    >(mount);

                    if (!real_mount) {
                        CE_LOG(
                            CECommon::LogLevel::Error,
                            "[ProjectFSBrowser] Directory is not backed by DirectoryFileProvider: {}",
                            node.vfs_path
                        );
                    }
                    else {
                        namespace fs = std::filesystem;

                        const fs::path relative_path =
                            fs::path(node.vfs_path).lexically_relative(
                                fs::path(mEditorInstance.GetProject()->GetProjectVFSRoot())
                            );

                        const fs::path physical_path =
                            fs::path(real_mount->GetBasePath()) / relative_path;

                        if (!OpenInFileExplorer(physical_path)) {
                            CE_LOG(
                                CECommon::LogLevel::Error,
                                "[ProjectFSBrowser] Failed to open directory in file explorer: {}",
                                physical_path.string()
                            );
                        }
                    }
                }

                if (ImGui::IsItemHovered()) {
                    ImGui::SetTooltip(
                        "Opens the selected directory in the systems file explorer"
                    );
                }

                ImGui::Separator();

                if (ImGui::MenuItem("Create Directory")) {
                    mCreateDirectoryParent = node.vfs_path;
                    mNewDirectoryName.clear();
                    mCreateDirectoryPopup = true;
                }

                if (ImGui::MenuItem("Create File")) {
                    mCreateFileParent = node.vfs_path;
                    mNewFileName.clear();
                    mCreateFilePopup = true;
                }

                ImGui::Separator();

                if (ImGui::MenuItem("Rename")) {
                    mRenamePath = node.vfs_path;
                    mRenameOldName = node.name;
                    mRenameNewName = node.name;
                    mRenameIsDirectory = true;
                    mRenameError.clear();
                    mRenamePopup = true;
                }

                if (ImGui::MenuItem("Delete")) {
                    mPendingOperation = PendingOperation::Delete;
                    mPendingPath = node.vfs_path;
                    mPendingIsDirectory = true;
                }

                ImGui::EndPopup();
            }

            if (open) {
                LoadDirectory(node);

                for (auto& child : node.children)
                    DrawNode(child);

                ImGui::TreePop();
            }
        }
        else {
            ImGui::TreeNodeEx(
                node.name.c_str(),
                ImGuiTreeNodeFlags_Leaf |
                ImGuiTreeNodeFlags_NoTreePushOnOpen |
                ImGuiTreeNodeFlags_SpanAvailWidth
            );

            if (ImGui::IsItemHovered() &&
                ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                if (!mEditorInstance.GetAssetEditorManager().Open(node.vfs_path)) {
                    CE_LOG(
                        CECommon::LogLevel::Error,
                        "[ProjectFSBrowser] Failed to open asset, {}",
                        node.vfs_path
                    );
                }
            }

            if (ImGui::BeginPopupContextItem("FileContextMenu")) {
                if (ImGui::MenuItem("Open")) {
                    if (!mEditorInstance.GetAssetEditorManager().Open(node.vfs_path)) {
                        CE_LOG(
                            CECommon::LogLevel::Error,
                            "[ProjectFSBrowser] Failed to open asset, {}",
                            node.vfs_path
                        );
                    }
                }

                if (ImGui::MenuItem("Rename")) {
                    mRenamePath = node.vfs_path;
                    mRenameOldName = node.name;
                    mRenameNewName = node.name;
                    mRenameIsDirectory = false;
                    mRenamePopup = true;
                    mRenameError.clear();
                }

                ImGui::Separator();

                if (ImGui::MenuItem("Copy Path")) {
                    auto* mount = mEditorInstance.GetVFS().GetProvider(node.vfs_path);

                    namespace fs = std::filesystem;
                    fs::path path = node.vfs_path;
                    fs::path base = mEditorInstance.GetProject()->GetProjectVFSRoot();
                    fs::path result = path.lexically_relative(base);

                    auto* real_mount = dynamic_cast<
                        CE::Common::FS::OSFS::DirectoryFileProvider*
                    >(mount);

                    if (!real_mount) {
                        CE_LOG(
                            CECommon::LogLevel::Error,
                            "[ProjectFSBrowser] Project root was not OSFS::DirectoryFileProvider"
                        );
                    }
                    else {
                        fs::path out = result / real_mount->GetBasePath();
                        ImGui::SetClipboardText(out.string().c_str());
                    }
                }

                ImGui::Separator();

                if (ImGui::MenuItem("Delete")) {
                    mPendingOperation = PendingOperation::Delete;
                    mPendingPath = node.vfs_path;
                    mPendingIsDirectory = false;
                }

                ImGui::EndPopup();
            }
        }

        ImGui::PopID();
    }

    void ProjectFSBrowser::Draw() {
        if (!mWindowOpen)
            return;

        bool open = mWindowOpen;

        if (!mEditorInstance.ProjectLoaded()) {
            mInitialized = false;
            mRoot = FSNode{};
            mCurrentProjectRoot.clear();

            if (ImGui::Begin(GetWindowName().c_str(), &open))
                ImGui::TextDisabled("No project loaded");

            mWindowOpen = open;
            ImGui::End();
            return;
        }

        auto project = mEditorInstance.GetProject();

        if (!project) {
            if (ImGui::Begin(GetWindowName().c_str(), &open))
                ImGui::TextDisabled("No project available");

            mWindowOpen = open;
            ImGui::End();
            return;
        }

        const std::string project_root = project->GetProjectVFSRoot();

        if (!mInitialized || mCurrentProjectRoot != project_root) {
            SetRoot(project_root);
            mCurrentProjectRoot = project_root;
            mInitialized = true;
        }

        if (ImGui::Begin(GetWindowName().c_str(), &open)) {
            if (ImGui::Button("Refresh"))
                mPendingOperation = PendingOperation::Refresh;

            ImGui::Separator();

            LoadDirectory(mRoot);

            for (auto& child : mRoot.children)
                DrawNode(child);

            if (ImGui::BeginPopupContextWindow(
                "BackgroundContextMenu",
                ImGuiPopupFlags_MouseButtonRight |
                ImGuiPopupFlags_NoOpenOverItems
            )) {
                if (ImGui::MenuItem("Create Directory")) {
                    mCreateDirectoryParent = mRoot.vfs_path;
                    mNewDirectoryName.clear();
                    mCreateDirectoryPopup = true;
                }

                if (ImGui::MenuItem("Create File")) {
                    mCreateFileParent = mRoot.vfs_path;
                    mNewFileName.clear();
                    mCreateFilePopup = true;
                }

                ImGui::Separator();

                if (ImGui::MenuItem("Refresh"))
                    mPendingOperation = PendingOperation::Refresh;

                ImGui::EndPopup();
            }
        }

        // Process pending filesystem operations after recursive traversal.
        switch (mPendingOperation) {
            case PendingOperation::Refresh:
                Refresh();
                break;

            case PendingOperation::Delete: {
                auto& vfs = mEditorInstance.GetVFS();

                if (mPendingIsDirectory)
                    vfs.DeleteDir(mPendingPath);
                else
                    vfs.DeleteFile(mPendingPath);

                Refresh();
                break;
            }

            default:
                break;
        }

        mPendingOperation = PendingOperation::None;
        mPendingPath.clear();
        mPendingIsDirectory = false;

        // Create Directory popup.
        if (mCreateDirectoryPopup) {
            ImGui::OpenPopup("Create Directory");
            mCreateDirectoryPopup = false;
        }

        if (ImGui::BeginPopupModal(
            "Create Directory",
            nullptr,
            ImGuiWindowFlags_AlwaysAutoResize
        )) {
            ImGui::InputText("Directory Name", &mNewDirectoryName);

            if (ImGui::Button("Create", ImVec2(120, 0))) {
                if (!mNewDirectoryName.empty()) {
                    std::string path = mCreateDirectoryParent;

                    if (!path.empty() && path.back() != '/')
                        path += '/';

                    path += mNewDirectoryName;

                    auto& vfs = mEditorInstance.GetVFS();
                    vfs.CreateDir(path);

                    Refresh();
                    ImGui::CloseCurrentPopup();
                }
            }

            ImGui::SameLine();

            if (ImGui::Button("Cancel", ImVec2(120, 0)))
                ImGui::CloseCurrentPopup();

            ImGui::EndPopup();
        }

        // Create File popup.
        if (mCreateFilePopup) {
            ImGui::OpenPopup("Create File");
            mCreateFilePopup = false;
        }

        if (ImGui::BeginPopupModal(
            "Create File",
            nullptr,
            ImGuiWindowFlags_AlwaysAutoResize
        )) {
            auto& creator_manager = mEditorInstance.GetAssetCreatorManager();
            const auto& creators = creator_manager.GetCreators();

            static int selected_creator = 0;

            if (creators.empty()) {
                ImGui::TextDisabled("No asset creators registered.");
            }
            else {
                if (selected_creator >= static_cast<int>(creators.size()))
                    selected_creator = 0;

                std::vector<const char*> creator_names;
                creator_names.reserve(creators.size());

                for (const auto& creator : creators)
                    creator_names.push_back(creator->GetName().data());

                if (ImGui::InputText("File Name", &mNewFileName))
                    mCreateFileError.clear();

                if (ImGui::Combo(
                    "Asset Type",
                    &selected_creator,
                    creator_names.data(),
                    static_cast<int>(creator_names.size())
                )) {
                    mCreateFileError.clear();
                }

                const auto& selected = creators[selected_creator];

                ImGui::TextDisabled(
                    "Extension: %.*s",
                    static_cast<int>(selected->GetExtension().size()),
                    selected->GetExtension().data()
                );

                if (ImGui::Button("Create", ImVec2(120, 0))) {
                    mCreateFileError.clear();

                    if (mNewFileName.empty()) {
                        mCreateFileError = "File name cannot be empty.";
                    }
                    else {
                        std::string path = mCreateFileParent;

                        if (!path.empty() && path.back() != '/')
                            path += '/';

                        path += mNewFileName;

                        const std::string extension(selected->GetExtension());

                        if (!extension.empty()) {
                            if (path.size() < extension.size() ||
                                path.compare(
                                    path.size() - extension.size(),
                                    extension.size(),
                                    extension
                                ) != 0) {
                                path += extension;
                            }
                        }

                        auto result = creator_manager.Create(
                            selected->GetName(),
                            path
                        );

                        if (!result) {
                            mCreateFileError = result.GetError().message;

                            CE_LOG(
                                CECommon::LogLevel::Error,
                                "[ProjectFSBrowser] Failed to create asset '{}': {}",
                                path,
                                mCreateFileError
                            );
                        }
                        else {
                            Refresh();
                            ImGui::CloseCurrentPopup();
                        }
                    }
                }

                ImGui::SameLine();

                if (ImGui::Button("Cancel", ImVec2(120, 0))) {
                    mCreateFileError.clear();
                    ImGui::CloseCurrentPopup();
                }

                // Display creation errors.
                if (!mCreateFileError.empty()) {
                    ImGui::Spacing();
                    ImGui::Separator();

                    ImGui::PushStyleColor(
                        ImGuiCol_Text,
                        ImVec4(1.0f, 0.3f, 0.3f, 1.0f)
                    );

                    ImGui::TextWrapped("%s", mCreateFileError.c_str());

                    ImGui::PopStyleColor();
                }
            }

            ImGui::EndPopup();
        }

        // Rename popup.
        if (mRenamePopup) {
            ImGui::OpenPopup("Rename");
            mRenamePopup = false;
        }

        if (ImGui::BeginPopupModal(
            "Rename",
            nullptr,
            ImGuiWindowFlags_AlwaysAutoResize
        )) {
            ImGui::Text(
                "Renaming %s",
                mRenameIsDirectory ? "directory" : "file"
            );

            if (ImGui::InputText("New Name", &mRenameNewName))
                mRenameError.clear();

            if (ImGui::Button("Rename", ImVec2(120, 0))) {
                mRenameError.clear();

                if (mRenameNewName.empty()) {
                    mRenameError = "Name cannot be empty.";
                }
                else if (mRenameNewName == "." || mRenameNewName == ".." ||
                    mRenameNewName.find('/') != std::string::npos ||
                    mRenameNewName.find('\\') != std::string::npos) {
                    mRenameError = "Invalid name.";
                }
                else if (mRenameNewName == mRenameOldName) {
                    ImGui::CloseCurrentPopup();
                }
                else {
                    std::string new_name = mRenameNewName;

                    // Preserve the original file extension.
                    if (!mRenameIsDirectory) {
                        const size_t extension_pos = mRenameOldName.find_last_of('.');

                        if (extension_pos != std::string::npos && extension_pos > 0) {
                            const std::string extension =
                                mRenameOldName.substr(extension_pos);

                            if (new_name.size() < extension.size() ||
                                new_name.compare(
                                    new_name.size() - extension.size(),
                                    extension.size(),
                                    extension
                                ) != 0) {
                                new_name += extension;
                            }
                        }
                    }

                    const size_t parent_pos = mRenamePath.find_last_of('/');

                    std::string new_path;

                    if (parent_pos != std::string::npos)
                        new_path = mRenamePath.substr(0, parent_pos + 1);

                    new_path += new_name;

                    auto& vfs = mEditorInstance.GetVFS();
                    const bool success = mRenameIsDirectory
                        ? vfs.MoveDir(mRenamePath, new_path)
                        : vfs.MoveFile(mRenamePath, new_path);

                    if (!success) {
                        mRenameError = "Failed to rename " +
                            std::string(mRenameIsDirectory ? "directory: " : "file: ") +
                            mRenameOldName;

                        CE_LOG(
                            CECommon::LogLevel::Error,
                            "[ProjectFSBrowser] Failed to rename '{}'",
                            mRenamePath
                        );
                    }
                    else {
                        Refresh();
                        ImGui::CloseCurrentPopup();
                    }
                }
            }

            ImGui::SameLine();

            if (ImGui::Button("Cancel", ImVec2(120, 0))) {
                mRenameError.clear();
                ImGui::CloseCurrentPopup();
            }

            if (!mRenameError.empty()) {
                ImGui::Spacing();
                ImGui::Separator();

                ImGui::PushStyleColor(
                    ImGuiCol_Text,
                    ImVec4(1.0f, 0.3f, 0.3f, 1.0f)
                );

                ImGui::TextWrapped("%s", mRenameError.c_str());

                ImGui::PopStyleColor();
            }

            ImGui::EndPopup();
        }

        mWindowOpen = open;
        ImGui::End();
    }
}
