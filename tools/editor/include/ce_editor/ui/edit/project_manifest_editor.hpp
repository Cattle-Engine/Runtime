#pragma once

#include "ce_editor/ui/i_window.hpp"
#include "ce_editor/ui/toolbar.hpp"

namespace CE::Editor::UI {
    class ProjectManifestEditor : public IWindow {
        public:
                ProjectManifestEditor(EditorInstance& instance) : IWindow(instance, false) {}
                
                std::string GetWindowName() override;
                std::optional<ToolbarEntry> GetToolbarEntry() const override  {
                    return ToolbarEntry {
                        .menu = ToolbarMenu::Edit,
                        // .category = "Project",
                        .display_name = "Project Manifest",
                    };
                }
                void Draw() override;
        protected:
                bool mShowInMainToolbar = false; // NOLINT
    };
}