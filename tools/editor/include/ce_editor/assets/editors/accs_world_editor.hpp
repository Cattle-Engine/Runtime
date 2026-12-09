#include <memory>

#include "ce_runtime/accs/system_manager.hpp"
#include "ce_runtime/accs/world.hpp"
#include "ce_runtime/rendering/renderer.hpp"

#include "ce_editor/assets/asset_editor_manager.hpp"

namespace CE::Editor::Assets { 
    class ACCSWorldEditor : public IAssetEditor {
        public:
            void Open(std::string_view vfs_path) override;
            void Close() override;
            void Save() override;

            void Draw() override;
            std::string GetWindowName() override;
        private:
            void DrawWorldToWindow();

            // used to draw the ACCS world into a texture that we can use with ImGui
            Renderer::RenderTexture* mRenderTexture = nullptr;
            bool mOpen = false;
            std::string mDataPath;
            bool mDirty = false;

            std::unique_ptr<ACCS::World> mWorld;
            std::unique_ptr<ACCS::SystemManager> mSystems;
    };
}