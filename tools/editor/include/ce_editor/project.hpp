#pragma once

#include <string>
#include <string_view>

#include "ce_common/ce_project_manifest.hpp"
#include "ce_common/result.hpp"

#include "ce_editor/undoredo_system.hpp"

#include "ce_runtime/common/fs/vfs.hpp"
#include "ce_runtime/common/misc/gameinfo.hpp"

namespace CE::Editor {
    class Project {
        public:
            // VFS virtual path of the project root mount (e.g. "/project").
            // Throws std::runtime_error if the manifest cannot be read/parsed.
            Project(Common::FS::VFS::VFS& vfs, std::string_view vfs_project_root);

            // Returns the VFS virtual path of the project root (e.g. "/project").
            Status SaveManifest();
            std::string GetProjectVFSRoot() const;
            UndoRedoSystem& GetUndoRedoSys() const;

            ProjectManifest& GetManifest() { return mProjectManifest; }
            GameInfo& GetGameInfo() { return mGameInfo; }
        private:
            static constexpr const char* kProjectManifestName = "ce_project.yaml";
            static constexpr uint32_t kSupportedProjectVersion = 1;

            mutable UndoRedoSystem mUndoRedo;
            const std::string mProjectVFSRoot;
            Common::FS::VFS::VFS& mVFS;
            GameInfo mGameInfo;
            ProjectManifest mProjectManifest;
    };
}