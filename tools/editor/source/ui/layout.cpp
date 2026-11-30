#include <imgui.h>
#include <imgui_internal.h>

#include "ce_editor/ui/layout.hpp"

namespace CE::Editor::UI {
    void UILayout::Draw() {
        const ImGuiViewport* viewport = ImGui::GetMainViewport();

        ImGui::SetNextWindowPos(viewport->WorkPos);
        ImGui::SetNextWindowSize(viewport->WorkSize);
        ImGui::SetNextWindowViewport(viewport->ID);

        constexpr ImGuiWindowFlags kFlags =
            ImGuiWindowFlags_NoTitleBar |
            ImGuiWindowFlags_NoCollapse |
            ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoBringToFrontOnFocus |
            ImGuiWindowFlags_NoNavFocus |
            ImGuiWindowFlags_NoBackground |
            ImGuiWindowFlags_NoDocking;

        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));

        ImGui::Begin("EditorDockspaceHost", nullptr, kFlags);

        ImGui::PopStyleVar(3);

        mDockspaceID = ImGui::GetID("EditorDockspace");

        ImGui::DockSpace(
            mDockspaceID,
            ImVec2(0.0f, 0.0f),
            ImGuiDockNodeFlags_PassthruCentralNode
        );

        if (!mInitialized)
            InitialiseDefaultLayout();

        ImGui::End();
    }

    void UILayout::InitialiseDefaultLayout() {
        if (ImGui::DockBuilderGetNode(mDockspaceID) != nullptr)
            return;

        ImGui::DockBuilderAddNode(
            mDockspaceID,
            ImGuiDockNodeFlags_DockSpace
        );

        ImGui::DockBuilderSetNodeSize(
            mDockspaceID,
            ImGui::GetMainViewport()->WorkSize
        );

        mCenterNode = mDockspaceID;

        ImGui::DockBuilderSplitNode(
            mCenterNode,
            ImGuiDir_Left,
            0.22f,
            &mLeftNode,
            &mCenterNode
        );

        ImGui::DockBuilderDockWindow("Project Browser", mLeftNode);

        ImGui::DockBuilderFinish(mDockspaceID);

        mInitialized = true;
    }

    ImGuiID UILayout::GetDockNode(DockPosition position) const {
        switch (position) {
            case DockPosition::Center: return mCenterNode;
            case DockPosition::Left:   return mLeftNode;
            case DockPosition::Right:  return mRightNode;
            case DockPosition::Top:    return mTopNode;
            case DockPosition::Bottom: return mBottomNode;
        }

        return mCenterNode;
    }

    void UILayout::DockWindow(const char* name, DockPosition position) {
        const ImGuiID node = GetDockNode(position);

        if (node == 0)
            return;

        ImGui::SetNextWindowDockID(node, ImGuiCond_FirstUseEver);
    }

    void UILayout::Reset() {
        mInitialized = false;
    }
}