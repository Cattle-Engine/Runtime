#include <imgui.h>

#include "ce_editor/ui/settings_win.hpp"
#include "ce_editor/editor.hpp"

namespace CE::Editor::UI {
    void SettingsWindow::DrawGeneralPage() {
        ImGui::Text("Something cool to go here :P");
    }

    void SettingsWindow::DrawThemePage() {
        auto& theme_manager = mEditorInstance.GetThemeManager();

        const auto& themes = theme_manager.GetThemes();
        const auto current_theme = theme_manager.GetCurrentTheme();


        ImGui::Text("Theme");
        ImGui::Separator();

        if (ImGui::BeginCombo("Editor Theme", current_theme.name.c_str())) {
            for (const auto& theme : themes) {
                const bool is_selected = theme.internal_name == current_theme.internal_name;

                if (ImGui::Selectable(theme.name.c_str(), is_selected)) {
                    if (!is_selected) {
                        mThemeResult = theme_manager.SetTheme(theme.internal_name);
                    }
                }

                if (is_selected) {
                    ImGui::SetItemDefaultFocus();
                }
            }

            ImGui::EndCombo();
        }

        if (!mThemeResult) {
            ImGui::Spacing();

            ImGui::PushStyleColor(
                ImGuiCol_ChildBg,
                ImVec4(0.35f, 0.10f, 0.10f, 0.35f)
            );

            ImGui::BeginChild(
                "ThemeError",
                ImVec2(0, 50),
                ImGuiChildFlags_Borders
            );

            ImGui::PushStyleColor(
                ImGuiCol_Text,
                ImVec4(1.0f, 0.45f, 0.45f, 1.0f)
            );

            ImGui::TextUnformatted("Failed to apply theme");
            ImGui::PopStyleColor();

            ImGui::TextWrapped(
                "%s",
                mThemeResult.GetError().message.c_str()
            );

            ImGui::EndChild();
            ImGui::PopStyleColor();
        }
    }

    void SettingsWindow::Draw() {
        if (!ImGui::Begin("Settings", &mWindowOpen)) {
            ImGui::End();
            return;
        }

        // Sidebar
        ImGui::BeginChild("SettingsSideBar", ImVec2(160, 0), true);

        for (size_t i = 0; i < kSelectedPageNames.size(); i++) {
            const auto page = static_cast<SelectedPage>(i);

            if (ImGui::Selectable(kSelectedPageNames[i], mSelectedPage == page)) {
                mSelectedPage = page;
            }
        }

        ImGui::EndChild();

        // Main content
        ImGui::SameLine();

        ImGui::BeginChild("SettingsContent", ImVec2(0, 0), false);

        switch (mSelectedPage) {
            case SelectedPage::General:
                DrawGeneralPage();
                break;

            case SelectedPage::Theme:
                DrawThemePage();
                break;

            default:
                break;
        }

        ImGui::EndChild();

        ImGui::End();
    }
}