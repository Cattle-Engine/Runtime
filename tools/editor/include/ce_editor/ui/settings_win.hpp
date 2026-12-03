#pragma once

#include <array>
#include <string>

#include "ce_common/result.hpp"
#include "ce_editor/ui/i_window.hpp"

namespace CE::Editor::UI {
    class SettingsWindow : public IWindow {
        public:
            SettingsWindow(
                EditorInstance& instance
            ) : IWindow(instance, true, false) {}

            ~SettingsWindow() override = default;

            std::string GetWindowName() override { return "Settings"; }
            const std::string GetToolbarLocation() override { return "Edit"; }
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