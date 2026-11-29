#pragma once

#include "ce_editor/ui/i_window.hpp"

namespace CE::Editor::UI {
    class ProjectManifestEditor : public IWindow {
        public:
                using IWindow::IWindow;
                
                std::string GetWindowName() override;
                void Draw() override;
        protected:
                bool mShowInMainToolbar = false; // NOLINT
    };
}