#include "ce_editor/assets/creators/accs_world_creator.hpp"
#include "ce_runtime/accs/world.hpp"
#include "ce_runtime/accs/world_file.hpp"
#include "ce_common/tracelog.hpp"

namespace CE::Editor::Assets {
    Status ACCSWorldCreator::Create(std::string_view vfs_path) {
        ACCS::World world(mDepdencies);

        bool status =  ACCS::SaveWorldToFile(world, mVFS, vfs_path);

        if (!status) {
            return Error {
                .message = CECommon::GetLogs().back().second,
                .context = "CE::ACCS::SaveWorldToFile"
            };
        }

        return {};
    }
}