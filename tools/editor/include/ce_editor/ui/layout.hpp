#pragma once

#include <imgui.h>

namespace CE::Editor::UI {
    enum class DockPosition {
        Center,
        Left,
        Right,
        Top,
        Bottom,
    };

    class UILayout {
        public:
            void Draw();
            void Reset();

            void DockWindow(const char* name, DockPosition position);
        private:
            void InitialiseDefaultLayout();
            void UpdateDockNodes();
            ImGuiID GetDockNode(DockPosition position) const;

            ImGuiID mDockspaceID = 0;

            ImGuiID mCenterNode = 0;
            ImGuiID mLeftNode = 0;
            ImGuiID mRightNode = 0;
            ImGuiID mTopNode = 0;
            ImGuiID mBottomNode = 0;

            bool mInitialized = false;
    };
}