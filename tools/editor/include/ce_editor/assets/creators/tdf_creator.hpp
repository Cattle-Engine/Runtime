#pragma once

#include "ce_editor/assets/asset_creator_manager.hpp"
#include "ce_editor/editor.hpp"

namespace CE::Editor::Assets {
    class TDFCreator final : public IAssetCreator {
        public:
            explicit TDFCreator(EditorInstance& instance)
                : mInstance(instance) {}

            std::string_view GetName() const override {
                return "TDF Document";
            }

            std::string_view GetExtension() const override {
                return ".tdf";
            }

            Status Create(std::string_view vfs_path) override;

        private:
            EditorInstance& mInstance;
    };
}