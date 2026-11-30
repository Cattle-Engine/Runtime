
#include <imgui.h>
#include <imgui_internal.h>

#include "ce_common/tracelog.hpp"

#include "ce_editor/ui/layout.hpp"

namespace CE::Editor::UI {
    namespace {
        void FindDockNodes(
            ImGuiDockNode* node,
            ImGuiID& left,
            ImGuiID& center,
            ImGuiID& right,
            ImGuiID& top,
            ImGuiID& bottom
        ) {
            if (!node)
                return;

            if (node->IsLeafNode())
                return;

            ImGuiDockNode* child0 = node->ChildNodes[0];
            ImGuiDockNode* child1 = node->ChildNodes[1];

            if (!child0 || !child1)
                return;

            if (child0->IsLeafNode() && child1->IsLeafNode()) {
                if (node->SplitAxis == ImGuiAxis_X) {
                    left = child0->ID;
                    center = child1->ID;
                }
                else {
                    top = child0->ID;
                    bottom = child1->ID;
                }
            }

            FindDockNodes(child0, left, center, right, top, bottom);
            FindDockNodes(child1, left, center, right, top, bottom);
        }
    }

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

        if (!mInitialized)
            InitialiseDefaultLayout();

        ImGui::DockSpace(
            mDockspaceID,
            ImVec2(0.0f, 0.0f),
            ImGuiDockNodeFlags_PassthruCentralNode
        );

        ImGui::End();
    }

    void UILayout::InitialiseDefaultLayout() {
        ImGuiDockNode* root = ImGui::DockBuilderGetNode(mDockspaceID);

        if (!root) {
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

            ImGui::DockBuilderDockWindow(
                "Project Browser",
                mLeftNode
            );

            ImGui::DockBuilderFinish(mDockspaceID);
        }

        UpdateDockNodes();

        mInitialized = true;
    }

    void UILayout::UpdateDockNodes() {
        ImGuiDockNode* root = ImGui::DockBuilderGetNode(mDockspaceID);

        if (!root)
            return;

        mLeftNode = 0;
        mRightNode = 0;
        mTopNode = 0;
        mBottomNode = 0;
        mCenterNode = root->ID;

        FindDockNodes(
            root,
            mLeftNode,
            mCenterNode,
            mRightNode,
            mTopNode,
            mBottomNode
        );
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

        if (node == 0) {
            CE_LOG(
                CECommon::LogLevel::Error,
                "[UILayout] Dock node is zero!"
            );
            return;
        }

        ImGui::SetNextWindowDockID(node, ImGuiCond_FirstUseEver);
    }

    void UILayout::Reset() {
        mInitialized = false;
    }
}
