#include <utility>
#include "ce_editor/assets/asset_creator_manager.hpp"

namespace CE::Editor::Assets {
    void AssetCreatorManager::Register(std::unique_ptr<IAssetCreator> creator) {
        mCreators.push_back(std::move(creator));
    }

    Status AssetCreatorManager::Create(
        std::string_view creator_name,
        std::string_view vfs_path
    ) {
        for (auto& creator : mCreators) {
            if (creator->GetName() == creator_name) {
                return creator->Create(vfs_path);
            }
        }
 
        return Error {
            .message = "No asset creator found with name: " + std::string(creator_name),
            .context = "AssetCreatorManager::Create",
        };
    }
}