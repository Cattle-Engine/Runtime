#include <algorithm>
#include <vector>
#include <utility>

#include <SDL3/SDL_dialog.h>
#include <SDL3/SDL_messagebox.h>
#include "imgui.h"

#include "ce_common/tracelog.hpp"
#include "ce_editor/editor.hpp"
#include "ce_editor/ui/toolbar.hpp"

namespace CE::Editor::UI {
    namespace {
        void LoadProjectCallback(void* userdata, const char* const* filelist, int filter) {
            if (!filelist || !filelist[0]) return;

            auto instance = static_cast<EditorInstance*>(userdata);

            auto result = instance->LoadProject(filelist[0]);
            if (!result) {
                SDL_ShowSimpleMessageBox(
                    SDL_MESSAGEBOX_ERROR,
                    "CE Editor - Error",
                    result.GetError().message.c_str(),
                    instance->GetWindow().GetWindow()
                );
            }
        }
    }

    void MainViewPortToolBar::Draw() {
        if (ImGui::BeginMainMenuBar()) {
            // Draw registered window entries
            auto draw_window_entries = [&](ToolbarMenu menu) {
                struct WindowEntry {
                    IWindow* window;
                    ToolbarEntry entry;
                };

                std::vector<WindowEntry> entries;

                for (auto& window : mInstance.GetUIWindows()) {
                    auto entry = window->GetToolbarEntry();

                    if (!entry || entry->menu != menu) continue;

                    entries.push_back({
                        window.get(),
                        *entry
                    });
                }

                // Draw entries without a category
                for (auto& item : entries) {
                    if (!item.entry.category.empty()) continue;

                    bool open = item.window->IsWindowOpen();

                    if (ImGui::MenuItem(
                        item.entry.display_name.c_str(),
                        nullptr,
                        &open
                    )) {
                        item.window->SetWindowOpen(open);
                    }
                }

                // Collect categories
                std::vector<std::pair<std::string, std::vector<WindowEntry*>>> categories;

                for (auto& item : entries) {
                    if (item.entry.category.empty()) continue;

                    auto it = std::find_if(
                        categories.begin(),
                        categories.end(),
                        [&](const auto& category) {
                            return category.first == item.entry.category;
                        }
                    );

                    if (it == categories.end()) {
                        categories.emplace_back(
                            item.entry.category,
                            std::vector<WindowEntry*> { &item }
                        );
                    } else {
                        it->second.push_back(&item);
                    }
                }

                // Draw categorized entries
                for (auto& [category_name, category_entries] : categories) {
                    if (!ImGui::BeginMenu(category_name.c_str())) continue;

                    for (auto* item : category_entries) {
                        bool open = item->window->IsWindowOpen();

                        if (ImGui::MenuItem(
                            item->entry.display_name.c_str(),
                            nullptr,
                            &open
                        )) {
                            item->window->SetWindowOpen(open);
                        }
                    }

                    ImGui::EndMenu();
                }
            };

            // File
            if (ImGui::BeginMenu("File")) {
                if (ImGui::MenuItem("Load Project")) {
                    SDL_ShowOpenFolderDialog(
                        LoadProjectCallback,
                        static_cast<void*>(&mInstance),
                        nullptr,
                        nullptr,
                        false
                    );
                }

                ImGui::Separator();

                if (ImGui::BeginMenu("Recent Projects")) {
                    bool empty = std::all_of(
                        mInstance.GetRecentProjects().begin(),
                        mInstance.GetRecentProjects().end(),
                        [](const std::string& project) {
                            return project.empty();
                        }
                    );

                    if (empty) {
                        ImGui::TextDisabled("No recent projects");
                    } else {
                        for (const auto& file : mInstance.GetRecentProjects()) {
                            if (file.empty()) continue;

                            if (ImGui::MenuItem(file.c_str())) {
                                auto result = mInstance.LoadProject(file);

                                if (!result) {
                                    SDL_ShowSimpleMessageBox(
                                        SDL_MESSAGEBOX_ERROR,
                                        "CE Editor - Error",
                                        result.GetError().message.c_str(),
                                        mInstance.GetWindow().GetWindow()
                                    );
                                }
                            }
                        }
                    }

                    ImGui::EndMenu();
                }

                draw_window_entries(ToolbarMenu::File);

                ImGui::Separator();

                if (ImGui::MenuItem("Quit")) {
                    mInstance.Exit();
                }

                ImGui::EndMenu();
            }

            // Edit
            if (ImGui::BeginMenu("Edit")) {
                draw_window_entries(ToolbarMenu::Edit);
                ImGui::EndMenu();
            }

            // View
            if (ImGui::BeginMenu("View")) {
                draw_window_entries(ToolbarMenu::View);
                ImGui::EndMenu();
            }

            // // Tools
            // if (ImGui::BeginMenu("Tools")) {
            //     draw_window_entries(ToolbarMenu::Tools);
            //     ImGui::EndMenu();
            // }

            // // Window
            // if (ImGui::BeginMenu("Window")) {
            //     draw_window_entries(ToolbarMenu::Window);
            //     ImGui::EndMenu();
            // }

            // Push buttons to the right
            const float button_size = ImGui::GetFrameHeight();
            const float spacing = ImGui::GetStyle().ItemSpacing.x;
            const float total_width = (button_size * 2.0f) + spacing;

            ImGui::SameLine(ImGui::GetWindowWidth() - total_width - spacing);

            auto project = mInstance.GetProject();

            // Undo
            if (ImGui::ImageButton(
                "##Undo",
                static_cast<ImTextureRef>(
                    mInstance.GetThemeManager().GetNativeIconTexture(Icon::Undo)
                ),
                ImVec2(18.0f, 18.0f)
            )) {
                if (!project) {
                    CE_LOG(
                        CECommon::LogLevel::Warn,
                        "[MainViewPortToolbar] Could not undo as no project is loaded!"
                    );
                } else {
                    project->GetUndoRedoSys().Undo();
                }
            }

            ImGui::SameLine();

            // Redo
            if (ImGui::ImageButton(
                "##Redo",
                static_cast<ImTextureRef>(
                    mInstance.GetThemeManager().GetNativeIconTexture(Icon::Redo)
                ),
                ImVec2(18.0f, 18.0f)
            )) {
                if (!project) {
                    CE_LOG(
                        CECommon::LogLevel::Warn,
                        "[MainViewPortToolbar] Could not redo as no project is loaded!"
                    );
                } else {
                    project->GetUndoRedoSys().Redo();
                }
            }

            ImGui::EndMainMenuBar();
        }
    }
}