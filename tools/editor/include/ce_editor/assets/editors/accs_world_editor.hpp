#include <memory>

#include "ce_runtime/accs/system_manager.hpp"
#include "ce_runtime/accs/world.hpp"
#include "ce_runtime/rendering/renderer.hpp"

#include "ce_editor/assets/asset_editor_manager.hpp"

namespace CE::Editor::Assets { 
    class ACCSWorldEditor : public IAssetEditor {
        public:
            using IAssetEditor::IAssetEditor;

            void Open(std::string_view vfs_path) override;
            void Close() override;
            void Save() override;

            void Draw() override;
            std::string GetWindowName() override;
            bool HasUnsavedChanges() const override { return mDirty; }
        private:
            void DrawWorldToWindow();

            // used to draw the ACCS world into a texture that we can use with ImGui
            Renderer::RenderTexture* mRenderTexture = nullptr;
            bool mOpen = false;
            std::string mDataPath;
            bool mDirty = false;

            ACCS::ActorHandle mSelectedActor{};
            std::string mTexturePathBuffer;
            std::string mNewTag;

            std::unique_ptr<ACCS::World> mWorld;
            std::unique_ptr<ACCS::SystemManager> mSystems;
    };
}