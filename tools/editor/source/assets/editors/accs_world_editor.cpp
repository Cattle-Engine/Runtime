#include <memory>

#include "ce_common/tracelog.hpp"

#include "ce_editor/editor.hpp"
#include "ce_editor/assets/editors/accs_world_editor.hpp"

#include "ce_runtime/accs/serialization.hpp"
#include "ce_runtime/accs/system_manager.hpp"
#include "ce_runtime/accs/world.hpp"
#include "ce_runtime/accs/world_file.hpp"

namespace CE::Editor::Assets {
    void ACCSWorldEditor::Open(std::string_view vfs_path) {
        if (!mEditorInstance.GetVFS().FileExists(vfs_path)) {
            CE_LOG(CECommon::LogLevel::Error, "[ACCSWorldEditor] Cannot open file '{}' as it does not exist!", vfs_path);
            mOpen = false;
            return;
        }

        mWorld = std::make_unique<ACCS::World>(mEditorInstance.GetACCS().world, mEditorInstance.GetACCS().dependencies);
        mSystems = std::make_unique<ACCS::SystemManager>(mEditorInstance.GetACCS().dependencies);

        auto result = ACCS::LoadWorldFromFile(*mWorld, mEditorInstance.GetVFS(), vfs_path);

        if (result != ACCS::LoadResult::Ok) {
            CE_LOG(CECommon::LogLevel::Error, "[ACCSWorldEditor] Failed to load world from file");
            mOpen = false;
            mWorld.reset();
            mSystems.reset();
        }
    }

    void ACCSWorldEditor::Close() {

    }
}