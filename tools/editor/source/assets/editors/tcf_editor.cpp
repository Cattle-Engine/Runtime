#include <algorithm>
#include <cfloat>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <exception>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

#include <SDL3/SDL.h>
#include <imgui.h>
#include <imgui_stdlib.h>

#include "ce_editor/editor.hpp"

#include "ce_common/tcf.hpp"
#include "ce_editor/assets/editors/tcf_editor.hpp"
// #include "ce_editor/editor.hpp"
#include "ce_editor/ui/layout.hpp"
#include "ce_editor/undoredo_system.hpp"
#include "ce_runtime/common/fs/file_provider.hpp"
#include "ce_runtime/common/fs/ifile_stream.hpp"

namespace CE::Editor::Assets {
    namespace {
        namespace fs = std::filesystem;
        namespace tcf = CECommon::TCF;

        using Bytes = std::vector<uint8_t>;
        using BytesPtr = std::shared_ptr<const Bytes>;
        using Indexed = std::pair<size_t, TCFNode>;
        using Compression = tcf::TCFArchive::CompressionType;


        std::string JoinPath(const std::string& dir, const std::string& name) {
            return dir.empty() ? name : dir + "/" + name;
        }

        std::string ParentOf(const std::string& path) {
            const size_t pos = path.find_last_of('/');
            return pos == std::string::npos ? std::string{} : path.substr(0, pos);
        }

        std::string NameOf(const std::string& path) {
            const size_t pos = path.find_last_of('/');
            return pos == std::string::npos ? path : path.substr(pos + 1);
        }

        bool IsUnder(const std::string& path, const std::string& dir) {
            return path.size() > dir.size() && path.compare(0, dir.size(), dir) == 0 && path[dir.size()] == '/';
        }

        std::string LastComponent(const std::string& os_path) {
            const size_t pos = os_path.find_last_of("/\\");
            return pos == std::string::npos ? os_path : os_path.substr(pos + 1);
        }

        fs::path ToPath(const std::string& utf8) {
            return fs::u8path(utf8); // SDL hands us UTF-8
        }

        std::string PathToUtf8Generic(const fs::path& p) {
#if defined(__cpp_char8_t)
            const auto s = p.generic_u8string();
            return std::string(s.begin(), s.end());
#else
            return p.generic_u8string();
#endif
        }

        // Picks "name", then "name (2)", "name (3)", ... until the full path is free.
        std::string UniqueLeaf(const std::string& dir, const std::string& leaf, const std::unordered_set<std::string>& taken) {
            if (!taken.count(JoinPath(dir, leaf)))
                return leaf;

            std::string stem = leaf, ext;
            const size_t dot = leaf.find_last_of('.');
            if (dot != std::string::npos && dot > 0) {
                stem = leaf.substr(0, dot);
                ext = leaf.substr(dot);
            }
            for (int n = 2;; ++n) {
                std::string candidate = stem + " (" + std::to_string(n) + ")" + ext;
                if (!taken.count(JoinPath(dir, candidate)))
                    return candidate;
            }
        }

        bool ValidLeaf(const std::string& s) {
            return !s.empty() && s != "." && s != ".." && s.find_first_of("/\\") == std::string::npos;
        }

        int64_t NowMs() {
            using namespace std::chrono;
            return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
        }

        int64_t FileTimeMs(const fs::path& p) {
            using namespace std::chrono;
            std::error_code ec;
            const auto ft = fs::last_write_time(p, ec);
            if (ec)
                return NowMs();
            const auto sys = time_point_cast<system_clock::duration>(ft - fs::file_time_type::clock::now() + system_clock::now());
            return duration_cast<milliseconds>(sys.time_since_epoch()).count();
        }

        std::string FormatTime(int64_t ms) {
            if (ms <= 0)
                return "-";
            const std::time_t t = static_cast<std::time_t>(ms / 1000);
            std::tm tm{};
#ifdef _WIN32
            localtime_s(&tm, &t);
#else
            localtime_r(&t, &tm);
#endif
            char buf[32];
            std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M", &tm);
            return buf;
        }

        std::string FormatSize(size_t bytes) {
            char buf[32];
            if (bytes < 1024)
                std::snprintf(buf, sizeof(buf), "%zu B", bytes);
            else if (bytes < static_cast<size_t>(1024u * 1024u))
                std::snprintf(buf, sizeof(buf), "%.1f KiB", static_cast<double>(bytes) / 1024.0);
            else if (bytes < 1024ull * 1024ull * 1024ull)
                std::snprintf(buf, sizeof(buf), "%.2f MiB", static_cast<double>(bytes) / (1024.0 * 1024.0));
            else
                std::snprintf(buf, sizeof(buf), "%.2f GiB", static_cast<double>(bytes) / (1024.0 * 1024.0 * 1024.0));
            return buf;
        }

        const char* CompressionName(Compression c) {
            switch (c) {
                case Compression::Zstd: return "Zstd";
                case Compression::LZ4:  return "LZ4";
                case Compression::None: return "None";
            }
            return "?";
        }

        bool ReadWholeFile(const fs::path& path, Bytes& out) {
            std::ifstream f(path, std::ios::binary | std::ios::ate);
            if (!f)
                return false;
            const std::streamsize size = f.tellg();
            if (size < 0)
                return false;
            f.seekg(0);
            out.resize(static_cast<size_t>(size));
            return size == 0 || f.read(reinterpret_cast<char*>(out.data()), size).good();
        }

        uint64_t HashNodes(const std::vector<TCFNode>& nodes) {
            uint64_t h = 1469598103934665603ull; // FNV-1a
            auto mix = [&h](const void* data, size_t n) {
                const auto* p = static_cast<const uint8_t*>(data);
                for (size_t i = 0; i < n; ++i) {
                    h ^= p[i];
                    h *= 1099511628211ull;
                }
            };
            for (const auto& n : nodes) {
                mix(n.path.data(), n.path.size());
                const uint8_t dir = n.is_dir ? 1 : 0;
                mix(&dir, 1);
                mix(&n.modified, sizeof(n.modified));
                if (n.data) {
                    const uint64_t sz = n.data->size();
                    mix(&sz, sizeof(sz));
                    mix(n.data->data(), n.data->size());
                }
            }
            return h;
        }

        const std::string kRootArg;

        void LoadDirectory(tcf::TCFArchive& archive, const std::string& dir, std::vector<TCFNode>& out) {
            const tcf::TCFDirectoryContents contents = archive.ListDirectory(dir.empty() ? kRootArg : dir);

            for (const auto& d : contents.directories) {
                const std::string path = JoinPath(dir, d.name);
                out.push_back(TCFNode{path, true, d.data_modified, nullptr});
                LoadDirectory(archive, path, out);
            }

            for (const auto& f : contents.files) {
                const std::string path = JoinPath(dir, f.name);

                tcf::TCFFile file = archive.OpenFile(path);
                if (!file.IsValid())
                    throw std::runtime_error("Failed to open file in archive: " + path);

                auto bytes = std::make_shared<Bytes>(static_cast<size_t>(file.Size()));
                if (!bytes->empty() && !file.Read(bytes->data(), bytes->size())) {
                    archive.CloseFile(file);
                    throw std::runtime_error("Failed to read file in archive: " + path);
                }
                archive.CloseFile(file);

                out.push_back(TCFNode{path, false, f.data_modified, std::move(bytes)});
            }
        }

        std::vector<TCFNode> LoadArchive(std::istream& stream) {
            tcf::TCFArchive archive(stream);
            std::vector<TCFNode> out;
            LoadDirectory(archive, "", out);
            return out;
        }

        // The writer wants a seekable stream (it patches the header at the end), so build
        // in memory and let the caller copy the bytes to the VFS file.
        std::string BuildArchive(const std::vector<TCFNode>& nodes, Compression compression) {
            std::ostringstream buffer(std::ios::binary);
            {
                tcf::TCFWriter writer(buffer);
                writer.SetCompression(compression);

                for (const auto& n : nodes)
                    if (n.is_dir && !writer.AddDirectory(n.path, n.modified))
                        throw std::runtime_error("Failed to add directory: " + n.path);

                for (const auto& n : nodes) {
                    if (n.is_dir)
                        continue;
                    const void* data = n.data ? n.data->data() : nullptr;
                    const size_t size = n.data ? n.data->size() : 0;
                    if (!writer.AddFile(n.path, data, size, n.modified))
                        throw std::runtime_error("Failed to add file: " + n.path);
                }

                if (!writer.Finish())
                    throw std::runtime_error("Failed to finish archive");
            }
            return buffer.str();
        }

        // ----- tree cache ----------------------------------------------------

        TCFTree BuildTree(const std::vector<TCFNode>& nodes) {
            TCFTree t;
            t.kids.resize(nodes.size());
            t.parent.assign(nodes.size(), -1);
            t.by_path.reserve(nodes.size());

            for (size_t i = 0; i < nodes.size(); ++i)
                t.by_path[nodes[i].path] = i;

            for (size_t i = 0; i < nodes.size(); ++i) {
                const std::string parent = ParentOf(nodes[i].path);
                const auto it = parent.empty() ? t.by_path.end() : t.by_path.find(parent);
                if (it != t.by_path.end() && nodes[it->second].is_dir) {
                    t.parent[i] = static_cast<int>(it->second);
                    t.kids[it->second].push_back(i);
                } else {
                    t.roots.push_back(i);
                }
            }

            auto less = [&nodes](size_t a, size_t b) {
                if (nodes[a].is_dir != nodes[b].is_dir)
                    return nodes[a].is_dir; // folders first
                return NameOf(nodes[a].path) < NameOf(nodes[b].path);
            };
            std::sort(t.roots.begin(), t.roots.end(), less);
            for (auto& k : t.kids)
                std::sort(k.begin(), k.end(), less);
            return t;
        }
        // Delta command: removes `removed` (indices into the document before), inserts
        // `inserted` (indices into the document after). Add / remove / rename / new
        // folder are all expressed with it; node data is shared, never copied.
        class TCFEditCommand final : public ICommand {
        public:
            TCFEditCommand(std::shared_ptr<TCFState> state, std::vector<Indexed> removed, std::vector<Indexed> inserted)
                : mState(std::move(state)), mRemoved(std::move(removed)), mInserted(std::move(inserted)) {
                auto by_index = [](const Indexed& a, const Indexed& b) { return a.first < b.first; };
                std::sort(mRemoved.begin(), mRemoved.end(), by_index);
                std::sort(mInserted.begin(), mInserted.end(), by_index);
            }

            void Execute() override { Apply(mRemoved, mInserted); }
            void Undo() override { Apply(mInserted, mRemoved); }

        private:
            void Apply(const std::vector<Indexed>& out, const std::vector<Indexed>& in) {
                auto& n = mState->nodes;
                for (auto it = out.rbegin(); it != out.rend(); ++it)
                    if (it->first < n.size())
                        n.erase(n.begin() + static_cast<std::ptrdiff_t>(it->first));
                for (const auto& [index, node] : in)
                    n.insert(n.begin() + static_cast<std::ptrdiff_t>(std::min(index, n.size())), node);
                ++mState->revision;
            }

            std::shared_ptr<TCFState> mState;
            std::vector<Indexed> mRemoved;
            std::vector<Indexed> mInserted;
        };

        // ----- SDL dialogs (callbacks may run on another thread) -------------

        struct PickJob {
            std::shared_ptr<TCFDialogQueue> queue;
            std::string target_dir;
            bool folder = false;
        };

        void SDLCALL OnPicked(void* userdata, const char* const* filelist, int /*filter*/) {
            std::unique_ptr<PickJob> job(static_cast<PickJob*>(userdata));
            std::lock_guard lock(job->queue->mutex);

            if (!filelist) {
                job->queue->errors.push_back(std::string("File dialog error: ") + SDL_GetError());
                return;
            }

            TCFPick pick{job->target_dir, {}, job->folder};
            for (; *filelist; ++filelist) // empty list == cancelled
                pick.paths.emplace_back(*filelist);
            if (!pick.paths.empty())
                job->queue->picks.push_back(std::move(pick));
        }

        struct ExportJob {
            std::shared_ptr<TCFDialogQueue> queue;
            BytesPtr data;
        };

        void SDLCALL OnExportPicked(void* userdata, const char* const* filelist, int /*filter*/) {
            std::unique_ptr<ExportJob> job(static_cast<ExportJob*>(userdata));

            if (!filelist) {
                std::lock_guard lock(job->queue->mutex);
                job->queue->errors.push_back(std::string("File dialog error: ") + SDL_GetError());
                return;
            }
            if (!*filelist)
                return; // cancelled

            std::ofstream out(ToPath(*filelist), std::ios::binary | std::ios::trunc);
            const bool ok = out && (!job->data || job->data->empty() ||
                out.write(reinterpret_cast<const char*>(job->data->data()),
                          static_cast<std::streamsize>(job->data->size())));
            if (!ok) {
                std::lock_guard lock(job->queue->mutex);
                job->queue->errors.push_back(std::string("Failed to write file: ") + *filelist);
            }
        }

        // ----- tree drawing --------------------------------------------------

        // Everything a row wants to do is recorded here and executed after the table,
        // so the model is never mutated while it's being iterated.
        struct DrawCtx {
            const std::vector<TCFNode>& nodes;
            const TCFTree& tree;
            const std::vector<char>& visible; // empty when no filter
            bool filter_active;
            const std::string& target_dir;

            std::string remove_path;
            std::string rename_path;
            bool has_remove = false, has_rename = false;
            std::string new_folder_parent;
            bool has_new_folder = false;
            std::string add_files_target, add_folder_target;
            bool has_add_files = false, has_add_folder = false;
            int export_index = -1;
            std::string set_target;
            bool has_set_target = false;
        };

        void DrawTreeNode(DrawCtx& c, size_t i) {
            if (c.filter_active && !c.visible[i])
                return;

            const TCFNode& n = c.nodes[i];
            const auto& kids = c.tree.kids[i];
            const bool expandable = n.is_dir && !kids.empty();

            ImGui::PushID(n.path.c_str());
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::AlignTextToFramePadding();

            ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_SpanAvailWidth;
            if (!expandable)
                flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
            if (n.is_dir && n.path == c.target_dir)
                flags |= ImGuiTreeNodeFlags_Selected;
            if (expandable && c.filter_active)
                ImGui::SetNextItemOpen(true, ImGuiCond_Always);

            if (n.is_dir)
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.85f, 0.65f, 0.95f, 1.0f));
            const bool open = ImGui::TreeNodeEx("##node", flags, "%s", NameOf(n.path).c_str());
            if (n.is_dir)
                ImGui::PopStyleColor();
            const bool pushed = expandable && open;

            if (n.is_dir && ImGui::IsItemClicked(ImGuiMouseButton_Left)) {
                c.set_target = n.path;
                c.has_set_target = true;
            }

            if (ImGui::BeginPopupContextItem("##ctx")) {
                if (n.is_dir) {
                    if (ImGui::MenuItem("Add files here...")) {
                        c.add_files_target = n.path;
                        c.has_add_files = true;
                    }
                    if (ImGui::MenuItem("Add folder here...")) {
                        c.add_folder_target = n.path;
                        c.has_add_folder = true;
                    }
                    if (ImGui::MenuItem("New folder...")) {
                        c.new_folder_parent = n.path;
                        c.has_new_folder = true;
                    }
                    ImGui::Separator();
                } else if (ImGui::MenuItem("Extract...")) {
                    c.export_index = static_cast<int>(i);
                }
                if (ImGui::MenuItem("Rename...")) {
                    c.rename_path = n.path;
                    c.has_rename = true;
                }
                if (ImGui::MenuItem("Remove")) {
                    c.remove_path = n.path;
                    c.has_remove = true;
                }
                ImGui::EndPopup();
            }

            // size
            ImGui::TableNextColumn();
            ImGui::AlignTextToFramePadding();
            if (n.is_dir)
                ImGui::TextDisabled("%zu item%s", kids.size(), kids.size() == 1 ? "" : "s");
            else
                ImGui::TextDisabled("%s", FormatSize(n.data ? n.data->size() : 0).c_str());

            // modified
            ImGui::TableNextColumn();
            ImGui::AlignTextToFramePadding();
            ImGui::TextDisabled("%s", FormatTime(n.modified).c_str());

            // actions
            ImGui::TableNextColumn();
            if (!n.is_dir) {
                if (ImGui::SmallButton("Save"))
                    c.export_index = static_cast<int>(i);
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("Extract to disk...");
                ImGui::SameLine();
            }
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.80f, 0.25f, 0.25f, 0.80f));
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.90f, 0.30f, 0.30f, 1.00f));
            if (ImGui::SmallButton("x")) {
                c.remove_path = n.path;
                c.has_remove = true;
            }
            ImGui::PopStyleColor(3);
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("Remove%s", n.is_dir ? " (with everything inside)" : "");

            if (pushed) {
                for (size_t k : kids)
                    DrawTreeNode(c, k);
                ImGui::TreePop();
            }
            ImGui::PopID();
        }
    } // namespace


    void TCFEditor::ShowAddDialog(const std::string& target_dir, bool folder) {
        // Window is optional; pass your SDL_Window* instead of nullptr to make dialogs modal.
        auto* job = new PickJob{mDialogs, target_dir, folder};
        if (folder)
            SDL_ShowOpenFolderDialog(OnPicked, job, nullptr, nullptr, /*allow_many=*/true);
        else
            SDL_ShowOpenFileDialog(OnPicked, job, nullptr, nullptr, 0, nullptr, /*allow_many=*/true);
    }

    void TCFEditor::ShowExportDialog(const TCFNode& node) {
        auto* job = new ExportJob{mDialogs, node.data};
        const std::string default_name = NameOf(node.path);
        SDL_ShowSaveFileDialog(OnExportPicked, job, nullptr, nullptr, 0, default_name.c_str());
    }


    std::string TCFEditor::GetWindowName() {
        std::string name = mTCFPath.empty()
            ? "TCF Editor - No file loaded"
            : "TCF Editor - " + mTCFPath;

        if (mDirty)
            name += '*';

        name += "###TCFEditor_";
        name += mTCFPath;
        return name;
    }

    void TCFEditor::Open(std::string_view vfs_path) {
        if (!mEditorInstance.GetVFS().FileExists(vfs_path)) {
            ShowEditorErrorBox("TCF file does not exist: " + std::string(vfs_path));
            mWindowOpen = false;
            return;
        }

        auto file = mEditorInstance.GetVFS().OpenFile(vfs_path);
        if (!file) {
            mWindowOpen = false;
            ShowEditorErrorBox("Failed to open TCF file: " + std::string(vfs_path));
            return;
        }

        auto stream = std::make_unique<Common::FS::VFS::IStream>(std::move(file));
        try {
            auto state = std::make_shared<TCFState>();
            state->nodes = LoadArchive(*stream);
            mState = std::move(state);
        } catch (const std::exception& e) {
            mWindowOpen = false;
            ShowEditorErrorBox("TCF file error: " + std::string(e.what()));
            return;
        }

        mTCFPath = vfs_path;
        mSavedHash = HashNodes(mState->nodes);
        mCheckedRevision = mState->revision;
        mTreeValid = false;
        ResetViewState();
        mDirty = false;
    }

    void TCFEditor::Close() {
        mWindowOpen = false;
        mTCFPath.clear();
        mState.reset();
        mTree = TCFTree{};
        mTreeValid = false;
        ResetViewState();
        mSavedHash = 0;
        mDirty = false;
    }

    void TCFEditor::Save() {
        if (!mEditorInstance.ProjectLoaded() || mTCFPath.empty() || !mState)
            return;

        // Build the whole archive first: if anything fails the original file is untouched.
        std::string bytes;
        try {
            bytes = BuildArchive(mState->nodes, mCompression);
        } catch (const std::exception& e) {
            ShowEditorErrorBox("Failed to build TCF archive: " + std::string(e.what()));
            return;
        }

        auto file = mEditorInstance.GetVFS().OpenFile(mTCFPath, Common::FS::VFS::OpenFlags::Write);
        if (!file) {
            ShowEditorErrorBox("Failed to save TCF file: " + mTCFPath);
            return;
        }

        {
            auto stream = Common::FS::VFS::IOStream(std::move(file));
            stream.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        }

        mSavedHash = HashNodes(mState->nodes);
        mDirty = false;
    }

    void TCFEditor::Draw() {
        if (!mWindowOpen)
            return;

        const std::string name = GetWindowName();

        mEditorInstance.GetUILayout().DockWindow(name.c_str(), UI::DockPosition::Center);
        ImGui::SetNextWindowSize(ImVec2(760, 520), ImGuiCond_FirstUseEver);

        bool window_open = true;

        const bool win_visible = ImGui::Begin(name.c_str(), &window_open);

        if (!window_open) {
            mCloseRequested = true;
        }

        if (!win_visible) {
            ImGui::End();
            return;
        }

        if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows)) {
            mEditorInstance.GetAssetEditorManager().SetLastFocusedEditor(this);
        }

        auto project = mEditorInstance.GetProject();
        if (!project) {
            ImGui::TextDisabled("No Project loaded");
            ImGui::End();
            return;
        }

        if (!mState) {
            ImGui::End();
            return;
        }

        const auto& nodes = mState->nodes;

        auto commit = [&](std::vector<Indexed> removed, std::vector<Indexed> inserted) {
            if (removed.empty() && inserted.empty())
                return;
            project->GetUndoRedoSys().ExecuteCommand<TCFEditCommand>(
                mState, std::move(removed), std::move(inserted));
        };

        // --- 1) results from SDL dialogs (commit BEFORE the tree is built for this frame) ---
        {
            std::vector<TCFPick> picks;
            std::vector<std::string> errors;
            {
                std::lock_guard lock(mDialogs->mutex);
                picks.swap(mDialogs->picks);
                errors.swap(mDialogs->errors);
            }

            for (const auto& err : errors)
                ShowEditorErrorBox(err);

            for (const auto& pick : picks) {
                std::unordered_set<std::string> taken;
                std::unordered_set<std::string> dirs;
                for (const auto& n : nodes) {
                    taken.insert(n.path);
                    if (n.is_dir)
                        dirs.insert(n.path);
                }

                // The target might have been removed since the dialog was opened.
                const std::string target = (pick.target_dir.empty() || dirs.contains(pick.target_dir)) ? pick.target_dir : "";

                std::vector<Indexed> inserted;
                size_t next = nodes.size();

                auto add_node = [&](TCFNode node) {
                    taken.insert(node.path);
                    inserted.emplace_back(next++, std::move(node));
                };

                for (const auto& os_path : pick.paths) {
                    const fs::path disk = ToPath(os_path);

                    if (!pick.folder) {
                        Bytes data;
                        if (!ReadWholeFile(disk, data)) {
                            ShowEditorErrorBox("Failed to read file: " + os_path);
                            continue;
                        }
                        const std::string leaf = UniqueLeaf(target, LastComponent(os_path), taken);
                        add_node(TCFNode{JoinPath(target, leaf), false, FileTimeMs(disk),
                                        std::make_shared<Bytes>(std::move(data)),});
                        continue;
                    }

                    // Whole folder, recursively.
                    std::string folder_name = LastComponent(PathToUtf8Generic(disk));
                    if (folder_name.empty())
                        folder_name = LastComponent(PathToUtf8Generic(disk.parent_path()));
                    if (!ValidLeaf(folder_name))
                        folder_name = "folder";

                    const std::string root = JoinPath(target, UniqueLeaf(target, folder_name, taken));
                    add_node(TCFNode{root, true, FileTimeMs(disk), nullptr});

                    std::error_code ec;
                    fs::recursive_directory_iterator it(disk, fs::directory_options::skip_permission_denied, ec);
                    for (; !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
                        const fs::path& p = it->path();
                        const std::string rel = PathToUtf8Generic(p.lexically_relative(disk));
                        if (rel.empty() || rel == ".")
                            continue;

                        std::error_code type_ec;
                        if (it->is_directory(type_ec)) {
                            add_node(TCFNode{JoinPath(root, rel), true, FileTimeMs(p), nullptr});
                        } else if (it->is_regular_file(type_ec)) {
                            Bytes data;
                            if (!ReadWholeFile(p, data)) {
                                ShowEditorErrorBox("Failed to read file: " + PathToUtf8Generic(p));
                                continue;
                            }
                            add_node(TCFNode{JoinPath(root, rel), false, FileTimeMs(p),
                                            std::make_shared<Bytes>(std::move(data))});
                        }
                    }
                    if (ec)
                        ShowEditorErrorBox("Error while reading folder " + os_path + ": " + ec.message());
                }
                commit({}, std::move(inserted));
            }
        }

        if (!mTreeValid || mTreeRevision != mState->revision) {
            mTree = BuildTree(nodes);
            mTreeRevision = mState->revision;
            mTreeValid = true;

            if (!mView.target_dir.empty()) {
                const auto it = mTree.by_path.find(mView.target_dir);
                if (it == mTree.by_path.end() || !nodes[it->second].is_dir)
                    mView.target_dir.clear();
            }
        }

        ImGui::BeginDisabled(!mDirty);
        if (ImGui::Button("Save"))
            Save();
        ImGui::EndDisabled();

        ImGui::SameLine();
        if (ImGui::Button("Add files..."))
            ShowAddDialog(mView.target_dir, false);

        ImGui::SameLine();
        if (ImGui::Button("Add folder..."))
            ShowAddDialog(mView.target_dir, true);

        ImGui::SameLine();
        const bool new_folder_clicked = ImGui::Button("New folder...");

        ImGui::SameLine();
        ImGui::SetNextItemWidth(80.0f);
        if (ImGui::BeginCombo("##compression", CompressionName(mCompression))) {
            for (Compression c : {Compression::Zstd, Compression::LZ4, Compression::None})
                if (ImGui::Selectable(CompressionName(c), c == mCompression))
                    mCompression = c;
            ImGui::EndCombo();
        }
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Compression used when saving");

        ImGui::SameLine();
        mView.filter.Draw("Filter", 160.0f);

        size_t file_count = 0;
        size_t total_bytes = 0;
        for (const auto& n : nodes) {
            if (!n.is_dir) {
                ++file_count;
                total_bytes += n.data ? n.data->size() : 0;
            }
        }
        ImGui::TextDisabled("%zu file%s, %s  |  adding into: /%s  (click a folder to change)",
                            file_count, file_count == 1 ? "" : "s", FormatSize(total_bytes).c_str(),
                            mView.target_dir.c_str());
        ImGui::Separator();

        std::vector<char> visible;
        const bool filter_active = mView.filter.IsActive();
        if (filter_active) {
            visible.assign(nodes.size(), 0);
            for (size_t i = 0; i < nodes.size(); ++i) {
                if (!mView.filter.PassFilter(NameOf(nodes[i].path).c_str()))
                    continue;
                for (int k = static_cast<int>(i); k >= 0 && !visible[static_cast<size_t>(k)]; k = mTree.parent[static_cast<size_t>(k)])
                    visible[static_cast<size_t>(k)] = 1;
            }
        }

        DrawCtx ctx{nodes, mTree, visible, filter_active, mView.target_dir};

        constexpr ImGuiTableFlags kTableFlags =
            ImGuiTableFlags_Resizable |
            ImGuiTableFlags_RowBg |
            ImGuiTableFlags_BordersInnerV |
            ImGuiTableFlags_ScrollY |
            ImGuiTableFlags_SizingFixedFit;

        if (ImGui::BeginTable("##tcf_tree", 4, kTableFlags)) {
            ImGui::TableSetupScrollFreeze(0, 1);
            ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch, 1.0f);
            ImGui::TableSetupColumn("Size", ImGuiTableColumnFlags_WidthFixed, 90.0f);
            ImGui::TableSetupColumn("Modified", ImGuiTableColumnFlags_WidthFixed, 120.0f);
            ImGui::TableSetupColumn("##actions", ImGuiTableColumnFlags_WidthFixed | ImGuiTableColumnFlags_NoResize, 64.0f);
            ImGui::TableHeadersRow();

            for (size_t root : mTree.roots)
                DrawTreeNode(ctx, root);

            ImGui::EndTable();
        }

        if (ctx.has_set_target)
            mView.target_dir = ctx.set_target;
        if (ctx.has_add_files)
            ShowAddDialog(ctx.add_files_target, false);
        if (ctx.has_add_folder)
            ShowAddDialog(ctx.add_folder_target, true);
        if (ctx.export_index >= 0)
            ShowExportDialog(nodes[static_cast<size_t>(ctx.export_index)]);

        if (ctx.has_rename) {
            mView.popup_path = ctx.rename_path;
            mView.popup_buf = NameOf(ctx.rename_path);
            mView.open_rename = true;
        }
        if (ctx.has_new_folder || new_folder_clicked) {
            mView.popup_path = ctx.has_new_folder ? ctx.new_folder_parent : mView.target_dir;
            mView.popup_buf = "New Folder";
            mView.open_new_folder = true;
        }

        bool committed = false;

        if (ctx.has_remove) {
            std::vector<Indexed> removed;
            for (size_t i = 0; i < nodes.size(); ++i)
                if (nodes[i].path == ctx.remove_path || IsUnder(nodes[i].path, ctx.remove_path))
                    removed.emplace_back(i, nodes[i]);
            commit(std::move(removed), {});
            committed = true;
        }

        if (mView.open_rename) {
            ImGui::OpenPopup("Rename##tcf");
            mView.open_rename = false;
            mView.focus_popup = true;
        }
        if (mView.open_new_folder) {
            ImGui::OpenPopup("New folder##tcf");
            mView.open_new_folder = false;
            mView.focus_popup = true;
        }

        if (ImGui::BeginPopupModal("Rename##tcf", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            if (mView.focus_popup) {
                ImGui::SetKeyboardFocusHere();
                mView.focus_popup = false;
            }
            const bool enter = ImGui::InputText("##name", &mView.popup_buf, ImGuiInputTextFlags_EnterReturnsTrue);

            const std::string new_path = JoinPath(ParentOf(mView.popup_path), mView.popup_buf);
            const bool unchanged = new_path == mView.popup_path;
            const bool clash = !unchanged && mTree.by_path.count(new_path) != 0;
            const bool valid = ValidLeaf(mView.popup_buf) && !clash && !unchanged;

            if (clash)
                ImGui::TextColored(ImVec4(0.9f, 0.4f, 0.4f, 1.0f), "\"%s\" already exists", mView.popup_buf.c_str());
            else if (!mView.popup_buf.empty() && !ValidLeaf(mView.popup_buf))
                ImGui::TextColored(ImVec4(0.9f, 0.4f, 0.4f, 1.0f), "Invalid name");

            ImGui::BeginDisabled(!valid);
            const bool ok = ImGui::Button("OK");
            ImGui::EndDisabled();
            ImGui::SameLine();
            const bool cancel = ImGui::Button("Cancel");

            if ((ok || enter) && valid && !committed) {
                // Renaming a folder moves everything inside it, so patch every affected path.
                std::vector<Indexed> removed;
                std::vector<Indexed> inserted;
                for (size_t i = 0; i < nodes.size(); ++i) {
                    const TCFNode& n = nodes[i];
                    if (n.path == mView.popup_path || IsUnder(n.path, mView.popup_path)) {
                        TCFNode renamed = n;
                        renamed.path = new_path + n.path.substr(mView.popup_path.size());
                        removed.emplace_back(i, n);
                        inserted.emplace_back(i, std::move(renamed));
                    }
                }
                if (mView.target_dir == mView.popup_path)
                    mView.target_dir = new_path;
                commit(std::move(removed), std::move(inserted));
                committed = true;
                ImGui::CloseCurrentPopup();
            } else if (cancel) {
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }

        if (ImGui::BeginPopupModal("New folder##tcf", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            if (mView.focus_popup) {
                ImGui::SetKeyboardFocusHere();
                mView.focus_popup = false;
            }
            const bool enter = ImGui::InputText("##name", &mView.popup_buf, ImGuiInputTextFlags_EnterReturnsTrue);

            const std::string new_path = JoinPath(mView.popup_path, mView.popup_buf);
            const bool clash = mTree.by_path.contains(new_path);
            const bool valid = ValidLeaf(mView.popup_buf) && !clash;

            if (clash)
                ImGui::TextColored(ImVec4(0.9f, 0.4f, 0.4f, 1.0f), "\"%s\" already exists", mView.popup_buf.c_str());
            else if (!mView.popup_buf.empty() && !ValidLeaf(mView.popup_buf))
                ImGui::TextColored(ImVec4(0.9f, 0.4f, 0.4f, 1.0f), "Invalid name");

            ImGui::BeginDisabled(!valid);
            const bool ok = ImGui::Button("Create");
            ImGui::EndDisabled();
            ImGui::SameLine();
            const bool cancel = ImGui::Button("Cancel");

            if ((ok || enter) && valid && !committed) {
                std::vector<Indexed> inserted;
                inserted.emplace_back(nodes.size(), TCFNode{new_path, true, NowMs(), nullptr});
                commit({}, std::move(inserted));
                committed = true;
                ImGui::CloseCurrentPopup();
            } else if (cancel) {
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }

        // Dirty state follows the undo stack. Only re-hash when something changed;
        // hashing a big archive every frame would be wasteful.
        if (mState->revision != mCheckedRevision) {
            mCheckedRevision = mState->revision;
            mDirty = HashNodes(mState->nodes) != mSavedHash;
        }

        ImGui::End();
    }

    void TCFEditor::ResetViewState() {
        mView.filter.Clear();
        mView.target_dir.clear();
        mView.popup_path.clear();
        mView.popup_buf.clear();
        mView.open_rename = false;
        mView.open_new_folder = false;
        mView.focus_popup = false;
    }
} // namespace CE::Editor::Assets