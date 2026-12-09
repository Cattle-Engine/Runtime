#include <memory>

#include "ce_common/tracelog.hpp"

#include "ce_editor/editor.hpp"
#include <imgui.h>
#include "ce_editor/assets/editors/accs_world_editor.hpp"

#include "ce_runtime/accs/serialization.hpp"
#include "ce_runtime/accs/system.hpp"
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
            return;
        }

        auto& renderer = mEditorInstance.GetRenderer();
        mDataPath = vfs_path;
        mDirty = false;
        mOpen = true;
    }

    void ACCSWorldEditor::Close() {
        mWorld.reset();
        mSystems.reset();

        mDataPath.clear();
        mEditorInstance.GetRenderer().DestroyRenderTexture(mRenderTexture);
        mOpen = false;
        mDirty = false;
    }

    void ACCSWorldEditor::Save() {

    }

    void ACCSWorldEditor::DrawWorldToWindow() {
        auto& renderer = mEditorInstance.GetRenderer();

        const ImVec2 viewport_size = ImGui::GetContentRegionAvail();
        
        const int width = static_cast<int>(viewport_size.x);
        const int height = static_cast<int>(viewport_size.y);

        if (width <= 0 || height <= 0) {
            return;
        }

        if (!mRenderTexture) {
            mRenderTexture = renderer.CreateRenderTexture(width, height);
        }

        const int current_width = mRenderTexture->GetWidth();
        const int current_height = mRenderTexture->GetHeight();

        // only resize the texture on a 25% increase
        if (width > current_width * 1.25f || height > current_height * 1.25f || // NOLINT
            width < current_width * 0.75f || height < current_height * 0.75f) { // NOLINT
            renderer.ResizeRenderTexture(mRenderTexture, width, height);
        }

        renderer.BeginRenderTarget(mRenderTexture);

        mSystems->Update(mEditorInstance.GetDeltaTime(), ACCS::FrameUpdateType::Render2D, *mWorld);
        mSystems->Update(mEditorInstance.GetDeltaTime(), ACCS::FrameUpdateType::Render3D, *mWorld);

        renderer.EndRenderTarget();

        ImGui::Image(
            ImTextureRef(renderer.GetNativeTextureHandle(mRenderTexture->GetTexture())), 
            viewport_size
        );
    } 

    void ACCSWorldEditor::Draw() {
        if (!mWindowOpen) return; 

        const std::string name = GetWindowName();

        mEditorInstance.GetUILayout().DockWindow(
            name.c_str(),
            UI::DockPosition::Center
        );

        bool window_open = true;

        const bool visible = ImGui::Begin(name.c_str(), &window_open);

        if (!window_open) {
            mCloseRequested = true;
        }

        if (!visible) {
            ImGui::End();
            return;
        }

        if (mOpen) {
            if (mWorld && mSystems) {

            } else {
                // very much unlikly but best to check
                ImGui::Text("Open is true but the world and systems are not initialised");
            }
        } else {
            ImGui::Text("No file opened!");
        }

        ImGui::End();
    }

    std::string ACCSWorldEditor::GetWindowName() {
        std::string name = mDataPath.empty()
            ? "TDF Editor - No file loaded"
            : "TDF Editor - " + mDataPath;

        if (mDirty)
            name += '*';

        name += "###TDFEditor_";
        name += mDataPath;

        return name;
    }
}