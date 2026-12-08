#include <memory>

#include "ce_runtime/accs/system_manager.hpp"
#include "ce_runtime/accs/world.hpp"

#include "ce_editor/assets/asset_editor_manager.hpp"

namespace CE::Editor::Assets { 
    class ACCSWorldEditor : public IAssetEditor {
        public:
            void Open(std::string_view vfs_path) override;
            void Close() override;
        private:
            bool mOpen;
            std::unique_ptr<ACCS::World> mWorld;
            std::unique_ptr<ACCS::SystemManager> mSystems;
    };
}