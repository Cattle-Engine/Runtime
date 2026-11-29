#include "ce_editor/undoredo_system.hpp"
#include <yaml-cpp/emittermanip.h>
#include "yaml-cpp/yaml.h"

#include "ce_runtime/common/misc/gameinfo.hpp"
#include "ce_runtime/common/fs/ifile_stream.hpp"
#include "ce_editor/project.hpp"
#include <algorithm>
#include <cctype>
#include <exception>
#include <filesystem>
#include <stdexcept>
#include <string>

namespace CE::Editor {
    namespace {
        template <typename T>
        T Required(const YAML::Node& node, const char* key) {
            const YAML::Node v = node[key];
            if (!v) {
                throw std::runtime_error(std::string("missing required key '") + key + "'");
            }
            return v.as<T>();
        }

        template <typename T>
        T Optional(const YAML::Node& node, const char* key, T fallback) {
            const YAML::Node v = node[key];
            return v ? v.as<T>() : fallback;
        }

        std::string ToLower(std::string s) {
            std::transform(s.begin(), s.end(), s.begin(),
                        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return s;
        }

        // Tool names / versions end up in paths, so keep them boring.
        bool IsSafeVersion(const std::string& v) {
            if (v.empty() || v.front() == '.') return false;
            return std::all_of(v.begin(), v.end(), [](unsigned char c) {
                return std::isalnum(c) || c == '.' || c == '-' || c == '_' || c == '+';
            });
        }

        bool IsSafeRelativePath(const std::filesystem::path& p) {
            if (p.empty() || p.is_absolute() || p.has_root_name() || p.has_root_directory()) return false;
            for (const auto& c : p) {
                if (c == "..") return false;
            }
            return true;
        }

        CE::Common::WindowMode ParseWindowMode(const std::string& text) {
            const std::string s = ToLower(text);
            if (s == "fullscreen") return CE::Common::WindowMode::Fullscreen;
            if (s == "borderless") return CE::Common::WindowMode::Borderless;
            if (s == "windowed") return CE::Common::WindowMode::Windowed;
            throw std::runtime_error("window_mode must be fullscreen, borderless or windowed");
        }

        const char* WindowModeName(CE::Common::WindowMode mode) {
            switch (mode) {
                case CE::Common::WindowMode::Fullscreen: return "fullscreen";
                case CE::Common::WindowMode::Borderless: return "borderless";
                default: return "windowed";
            }
        }

        CE::GameInfo ParseGameInfo(const YAML::Node& n) {
            CE::GameInfo g{};

            g.game_name = Required<std::string>(n, "game_name");
            g.game_version = Required<std::string>(n, "game_version");
            g.game_package_id = Required<std::string>(n, "package_id");
            g.startupFileName = Required<std::string>(n, "startup_file");

            g.windowWidth = Required<int>(n, "window_width");
            g.windowHeight = Required<int>(n, "window_height");
            g.windowTitle = Required<std::string>(n, "window_title");
            g.maxFPS = Required<int>(n, "max_fps");
            g.rendererName = Required<std::string>(n, "renderer");
            g.enableVSync = Required<bool>(n, "vsync");
            g.windowMode = ParseWindowMode(Required<std::string>(n, "window_mode"));
            g.resizableWindow = Required<bool>(n, "resizable");

            g.windowIcon = Optional<std::string>(n, "window_icon", "");
            g.pauseRenderingWhenFocusLostInWindowedMode = Optional<bool>(n, "no_render_on_focus_lost", false);
            g.pauseUpdateWhenFocusLost = Optional<bool>(n, "no_update_on_focus_lost", false);
            g.minWindowWidth = Required<int>(n, "min_window_width");
            g.minWindowHeight = Required<int>(n, "min_window_height");
            g.maxWindowWidth = Required<int>(n, "max_window_width");
            g.maxWindowHeight = Required<int>(n, "max_window_height");

            return g;
        }

        // Returns an empty string if valid, otherwise a description of the problem.
        std::string ValidateGameInfo(const CE::GameInfo& g) {
            const std::string& id = g.game_package_id;
            if (id.empty() || id.front() == '.' || id.back() == '.' ||
                id.find("..") != std::string::npos) {
                return "package_id must not be empty, start/end with '.', or contain '..'";
            }
            for (unsigned char c : id) {
                if (!std::isalnum(c) && c != '.' && c != '_' && c != '-') {
                    return "package_id may only contain ASCII letters, digits, '.', '_' and '-'";
                }
            }

            if (g.game_name.empty()) return "game_name must not be empty";
            if (g.game_version.empty()) return "game_version must not be empty";
            if (g.startupFileName.empty()) return "startup_file must not be empty";
            if (g.windowWidth <= 0 || g.windowHeight <= 0) return "window size must be positive";
            if (g.maxFPS <= 0) return "max_fps must be positive";

            const std::string r = ToLower(g.rendererName);
            if (r != "vulkan" && r != "software") return "renderer must be Vulkan or Software";

            if (g.minWindowWidth < 0 || g.minWindowHeight < 0 ||
                g.maxWindowWidth < 0 || g.maxWindowHeight < 0) {
                return "min/max window sizes must not be negative";
            }
            if (g.maxWindowWidth && g.minWindowWidth > g.maxWindowWidth) return "min_window_width > max_window_width";
            if (g.maxWindowHeight && g.minWindowHeight > g.maxWindowHeight) return "min_window_height > max_window_height";

            return {};
        }

        // Fills a ProjectManifest from the root of ce_project.yaml. Optional keys
        // that are missing keep the defaults declared in ce_project_manifest.hpp.
        // (The `gameinfo:` section is handled separately by ParseGameInfo.)
        ProjectManifest ParseProjectManifest(const YAML::Node& m, uint32_t supported_version) {
            const ProjectManifest defaults{};
            ProjectManifest pm{};

            pm.manifest_version = Required<uint32_t>(m, "manifest_version");
            if (pm.manifest_version != supported_version) {
                throw std::runtime_error("unsupported project manifest version " +
                                         std::to_string(pm.manifest_version));
            }

            pm.toolchain = Required<std::string>(m, "toolchain");
            pm.build_output = Optional<std::string>(m, "build_output", defaults.build_output.string());
            pm.game_data_file = Optional<std::string>(m, "game_data_file", defaults.game_data_file);
            pm.script_dir = Optional<std::string>(m, "script_dir", defaults.script_dir.string());
            pm.script_startup_file = Optional<std::string>(m, "script_startup_file", defaults.script_startup_file);

            // If the key is present it replaces the default list.
            if (const YAML::Node a = m["assets"]) {
                pm.assets.clear();
                for (const YAML::Node& p : a) pm.assets.emplace_back(p.as<std::string>());
            }

            if (const YAML::Node e = m["exclude"]) {
                pm.exclude.clear();
                for (const YAML::Node& p : e) pm.exclude.push_back(p.as<std::string>());
            }

            if (const YAML::Node sh = m["shaders"]) {
                if (!sh.IsMap()) throw std::runtime_error("'shaders' must be a map");
                const ShaderConfig& sd = defaults.shaders;
                pm.shaders.source_dir = Optional<std::string>(sh, "source_dir", sd.source_dir.string());
                pm.shaders.compiler = Optional<std::string>(sh, "compiler", sd.compiler);
                pm.shaders.compiler_version = Optional<std::string>(sh, "compiler_version", sd.compiler_version);
                pm.shaders.target_env = Optional<std::string>(sh, "target_env", sd.target_env);
                if (const YAML::Node inc = sh["include"]) {
                    for (const YAML::Node& p : inc) pm.shaders.include_dirs.emplace_back(p.as<std::string>());
                }
            }

            // Validation
            if (!IsSafeVersion(pm.shaders.compiler)) {
                throw std::runtime_error("shaders.compiler must be a plain tool name");
            }
            if (pm.shaders.compiler_version != "latest" && !IsSafeVersion(pm.shaders.compiler_version)) {
                throw std::runtime_error("shaders.compiler_version is not a valid version");
            }

            const std::filesystem::path data_name(pm.game_data_file);
            if (data_name.empty() || data_name.filename() != data_name) {
                throw std::runtime_error("game_data_file must be a plain file name");
            }
            if (!IsSafeRelativePath(pm.script_startup_file)) {
                throw std::runtime_error("script_startup_file must be a relative path inside script_dir");
            }

            return pm;
        }
    }
    
    Project::Project(Common::FS::VFS::VFS& vfs, std::string_view vfs_project_root)
        : mProjectVFSRoot(vfs_project_root) {

        // Build the VFS path to the manifest: "<root>/ce_project.yaml"
        std::string manifest_vfs_path = mProjectVFSRoot;
        if (!manifest_vfs_path.empty() && manifest_vfs_path.back() != '/') {
            manifest_vfs_path += '/';
        }
        manifest_vfs_path += kProjectManifestName;

        if (!vfs.FileExists(manifest_vfs_path)) {
            throw std::runtime_error(
                "Project manifest '" + manifest_vfs_path + "' does not exist in the VFS"
            );
        }

        auto file = vfs.OpenFile(manifest_vfs_path);
        if (!file || !file->IsOpen()) {
            throw std::runtime_error(
                "Failed to open project manifest '" + manifest_vfs_path + "' via VFS"
            );
        }

        const auto content = file->ReadToString();
        if (!content) {
            throw std::runtime_error(
                "Failed to read project manifest '" + manifest_vfs_path + "'"
            );
        }

        try {
            const YAML::Node m = YAML::Load(*content);

            // Everything except gameinfo -> mProjectManifest
            mProjectManifest = ParseProjectManifest(m, kSupportedProjectVersion);

            // gameinfo -> mGameInfo
            const YAML::Node gi = m["gameinfo"];
            if (!gi || !gi.IsMap()) {
                throw std::runtime_error("Missing 'gameinfo' section in: " + manifest_vfs_path);
            }

            mGameInfo = ParseGameInfo(gi);
            mGameInfo.dataFileName = mProjectManifest.game_data_file;

            const std::string gi_error = ValidateGameInfo(mGameInfo);
            if (!gi_error.empty()) {
                throw std::runtime_error("Gameinfo validation error: " + gi_error);
            }
            if (!IsSafeRelativePath(mGameInfo.startupFileName)) {
                throw std::runtime_error("Gameinfo validation error: startup_file must be a relative path");
            }
        } catch (const YAML::Exception& e) {
            throw std::runtime_error("Failed to parse '" + manifest_vfs_path + "': " + e.what());
        }
    }

    std::string Project::GetProjectVFSRoot() const {
        return mProjectVFSRoot;
    }

    UndoRedoSystem& Project::GetUndoRedoSys() const { return mUndoRedo; }
}