#pragma once

#include <array>
#include <string>

#include "ce_common/result.hpp"
#include "ce_editor/ui/i_window.hpp"
#include "ce_editor/ui/toolbar.hpp"

namespace CE::Editor::UI {
    class SettingsWindow : public IWindow {
        public:
            SettingsWindow(
                EditorInstance& instance
            ) : IWindow(instance, false) {}

            ~SettingsWindow() override = default;

            std::optional<ToolbarEntry> GetToolbarEntry() const override {
                return ToolbarEntry {
                    .menu = ToolbarMenu::Edit,
                    // .category = "Editor",
                    .display_name = "Editor Settings"
                };  
            }

            std::string GetWindowName() override { return "Settings"; }
            void Draw() override;
        private:
            enum class SelectedPage {
                General,
                Theme,
                Count,
            };

            static constexpr std::array<
                const char*, 
                static_cast<size_t>(SelectedPage::Count)
            > kSelectedPageNames = {
                "General",
                "Themes",
            };


            int PageToInt(SelectedPage page) {return static_cast<int>(page);}
            void DrawGeneralPage();
            void DrawThemePage();

            Status mThemeResult;

            SelectedPage mSelectedPage = SelectedPage::General;
    };  
}