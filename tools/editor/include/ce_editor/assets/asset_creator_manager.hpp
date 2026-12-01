#pragma once

#include <string>
#include <memory>
#include <vector>
#include <string_view>

#include "ce_common/result.hpp"

namespace CE::Editor::Assets {
    class IAssetCreator {
    public:
        virtual ~IAssetCreator() = default;

        virtual std::string_view GetName() const = 0;
        virtual std::string_view GetExtension() const = 0;

        virtual Status Create(std::string_view vfs_path) = 0;
    };

    class AssetCreatorManager {
    public:
        void Register(std::unique_ptr<IAssetCreator> creator);

        Status Create(
            std::string_view creator_name,
            std::string_view vfs_path
        );

        const std::vector<std::unique_ptr<IAssetCreator>>& GetCreators() const {
            return mCreators;
        }

    private:
        std::vector<std::unique_ptr<IAssetCreator>> mCreators;
    };
}