#pragma once

#include "ce_editor/assets/asset_creator_manager.hpp"
#include "ce_editor/editor.hpp"

namespace CE::Editor::Assets {
    class TCFCreator final : public IAssetCreator {
        public:
            explicit TCFCreator(EditorInstance& instance)
                : mInstance(instance) {}

            std::string_view GetName() const override {
                return "TCF Archive";
            }

            std::string_view GetExtension() const override {
                return ".tcf";
            }

            Status Create(std::string_view vfs_path) override;
        private:
            EditorInstance& mInstance;
    };
}