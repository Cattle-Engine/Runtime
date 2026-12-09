#include <memory>
#include <string>
#include <vector>

#include <imgui.h>
#include <imgui_stdlib.h>

#include "ce_common/tracelog.hpp"

#include "ce_editor/editor.hpp"
#include "ce_editor/assets/editors/accs_world_editor.hpp"
#include "ce_editor/ui/layout.hpp"

#include "ce_runtime/accs/serialization.hpp"
#include "ce_runtime/accs/system.hpp"
#include "ce_runtime/accs/system_manager.hpp"
#include "ce_runtime/accs/world.hpp"
#include "ce_runtime/accs/world_file.hpp"
#include "ce_runtime/accs/components/transform.hpp"
#include "ce_runtime/accs/components/2d_rendering.hpp"
#include "ce_runtime/accs/systems/sprite_renderer.hpp"
#include "ce_runtime/accs/systems/mesh_renderer.hpp"

namespace CE::Editor::Assets {
    void ACCSWorldEditor::Open(std::string_view vfs_path) {
        if (!mEditorInstance.GetVFS().FileExists(vfs_path)) {
            CE_LOG(CECommon::LogLevel::Error, "[ACCSWorldEditor] Cannot open file '{}' as it does not exist!", vfs_path);
            mOpen = false;
            return;
        }

        mWorld = std::make_unique<ACCS::World>(mEditorInstance.GetACCS().world, mEditorInstance.GetACCS().dependencies);
        mSystems = std::make_unique<ACCS::SystemManager>(mEditorInstance.GetACCS().dependencies);
        mSystems->RegisterSystem<ACCS::Systems::SpriteRenderer>(ACCS::FrameUpdateType::Render2D);
        mSystems->RegisterSystem<ACCS::Systems::MeshRenderer>(ACCS::FrameUpdateType::Render3D);

        auto result = ACCS::LoadWorldFromFile(*mWorld, mEditorInstance.GetVFS(), vfs_path);

        if (result != ACCS::LoadResult::Ok && result != ACCS::LoadResult::Partial) {
            CE_LOG(CECommon::LogLevel::Error, "[ACCSWorldEditor] Failed to load world from file");
            mOpen = false;
            mWorld.reset();
            mSystems.reset();
            return;
        }

        if (result == ACCS::LoadResult::Partial) {
            CE_LOG(CECommon::LogLevel::Warn, "[ACCSWorldEditor] World loaded with some components skipped or dropped");
        }

        mDataPath = vfs_path;
        mDirty = false;
        mOpen = true;
    }

    void ACCSWorldEditor::Close() {
        mWorld.reset();
        mSystems.reset();
        mSelectedActor = {};
        mTexturePathBuffer.clear();
        mNewTag.clear();

        mDataPath.clear();
        if (mRenderTexture) {
            mEditorInstance.GetRenderer().DestroyRenderTexture(mRenderTexture);
            mRenderTexture = nullptr;
        }
        mOpen = false;
        mDirty = false;
    }

    void ACCSWorldEditor::Save() {
        if (!mOpen || !mWorld || mDataPath.empty()) {
            return;
        }

        if (ACCS::SaveWorldToFile(*mWorld, mEditorInstance.GetVFS(), mDataPath)) {
            mDirty = false;
        }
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

        const float viewport_width = static_cast<float>(width);
        const float viewport_height = static_cast<float>(height);

        if (viewport_width > static_cast<float>(current_width) * 1.25f || viewport_height > static_cast<float>(current_height) * 1.25f ||
            viewport_width < static_cast<float>(current_width) * 0.75f || viewport_height < static_cast<float>(current_height) * 0.75f) {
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
        if (!mWindowOpen) {
            return;
        }

        const std::string name = GetWindowName();
        mEditorInstance.GetUILayout().DockWindow(name.c_str(), UI::DockPosition::Center);

        bool window_open = true;
        const bool visible = ImGui::Begin(name.c_str(), &window_open);

        if (!window_open) {
            mCloseRequested = true;
        }
        if (!visible) {
            ImGui::End();
            return;
        }

        const ImGuiIO& io = ImGui::GetIO();
        if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_S, false)) {
            Save();
        }

        if (!mOpen || !mWorld || !mSystems) {
            ImGui::TextDisabled("No world file opened.");
            ImGui::End();
            return;
        }

        if (ImGui::Button("Save")) {
            Save();
        }
        ImGui::SameLine();
        ImGui::TextDisabled("Ctrl+S");

        ImGui::Separator();

        const float left_width = 230.0f;
        if (ImGui::BeginTable("##world_editor_layout", 2,
                              ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersInnerV)) {
            ImGui::TableSetupColumn("Actors", ImGuiTableColumnFlags_WidthFixed, left_width);
            ImGui::TableSetupColumn("Inspector", ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableNextRow();

            ImGui::TableSetColumnIndex(0);
            ImGui::TextUnformatted("Actors");
            if (ImGui::Button("+ Create Actor")) {
                const ACCS::ActorHandle actor = mWorld->CreateActor();
                mWorld->SetActorName(actor, "Actor " + std::to_string(actor.index));
                mSelectedActor = actor;
                mDirty = true;
            }

            ImGui::BeginChild("##actor_list", ImVec2(0, 0), true);
            const std::vector<ACCS::ActorHandle> actors = mWorld->GetActors();
            if (!mWorld->IsActorAlive(mSelectedActor) && !actors.empty()) {
                mSelectedActor = actors.front();
            }

            for (const ACCS::ActorHandle actor : actors) {
                const std::string* actor_name = mWorld->GetActorName(actor);
                const std::string label = actor_name && !actor_name->empty()
                    ? *actor_name
                    : "Actor " + std::to_string(actor.index);

                ImGui::PushID(static_cast<int>(actor.index));
                if (ImGui::Selectable(label.c_str(), mSelectedActor == actor)) {
                    mSelectedActor = actor;
                    mNewTag.clear();
                    mTexturePathBuffer.clear();
                }
                ImGui::PopID();
            }
            ImGui::EndChild();

            ImGui::TableSetColumnIndex(1);
            if (!mWorld->IsActorAlive(mSelectedActor)) {
                ImGui::TextDisabled("Select or create an actor.");
            } else {
                ImGui::BeginChild("##actor_inspector", ImVec2(0, 0),
                                  ImGuiChildFlags_AlwaysUseWindowPadding);

                const std::string* actor_name = mWorld->GetActorName(mSelectedActor);
                std::string name = actor_name ? *actor_name : std::string{};
                if (ImGui::InputText("Name", &name)) {
                    mWorld->SetActorName(mSelectedActor, name);
                    mDirty = true;
                }

                bool active = mWorld->IsActorActive(mSelectedActor);
                if (ImGui::Checkbox("Active", &active)) {
                    mWorld->SetActorActive(mSelectedActor, active);
                    mDirty = true;
                }

                ImGui::SameLine();
                if (ImGui::Button("Delete Actor")) {
                    mWorld->DestroyActor(mSelectedActor);
                    mSelectedActor = {};
                    mDirty = true;
                }

                ImGui::SeparatorText("Tags");
                const std::vector<std::string>* tags = mWorld->GetActorTags(mSelectedActor);
                if (tags) {
                    for (size_t i = 0; i < tags->size(); ++i) {
                        ImGui::PushID(static_cast<int>(i));
                        ImGui::BulletText("%s", (*tags)[i].c_str());
                        ImGui::SameLine();
                        if (ImGui::SmallButton("Remove")) {
                            mWorld->RemoveActorTag(mSelectedActor, (*tags)[i]);
                            mDirty = true;
                        }
                        ImGui::PopID();
                    }
                }
                ImGui::SetNextItemWidth(180.0f);
                ImGui::InputTextWithHint("##new_tag", "Add tag", &mNewTag);
                ImGui::SameLine();
                if (ImGui::Button("Add") && mWorld->AddActorTag(mSelectedActor, mNewTag)) {
                    mNewTag.clear();
                    mDirty = true;
                }

                ImGui::SeparatorText("Components");
                const std::vector<ACCS::ComponentID> component_ids =
                    mWorld->GetComponents(mSelectedActor);

                for (const ACCS::ComponentID component_id : component_ids) {
                    const std::string* component_name = mWorld->GetComponentName(component_id);
                    if (!component_name) {
                        continue;
                    }

                    ImGui::PushID(static_cast<int>(component_id.index));
                    if (ImGui::CollapsingHeader(component_name->c_str(),
                                                ImGuiTreeNodeFlags_DefaultOpen)) {
                        if (*component_name == "Transform") {
                            auto* transform = mWorld->GetComponent<ACCS::Components::Transform>(component_id);
                            if (transform) {
                                if (ImGui::DragFloat3("Position 3D", &transform->transform_3d.position.x, 0.1f)) {
                                    mDirty = true;
                                }
                                if (ImGui::DragFloat3("Rotation 3D", &transform->transform_3d.rotation.x, 0.1f)) {
                                    mDirty = true;
                                }
                                if (ImGui::DragFloat3("Scale 3D", &transform->transform_3d.scale.x, 0.1f)) {
                                    mDirty = true;
                                }
                                if (ImGui::DragFloat2("Position 2D", &transform->transform_2d.position.x, 0.1f)) {
                                    mDirty = true;
                                }
                                if (ImGui::DragFloat("Rotation 2D", &transform->transform_2d.rotation, 0.1f)) {
                                    mDirty = true;
                                }
                                if (ImGui::DragFloat2("Scale 2D", &transform->transform_2d.scale.x, 0.1f)) {
                                    mDirty = true;
                                }
                            }
                        } else if (*component_name == "Sprite2D") {
                            auto* sprite = mWorld->GetComponent<ACCS::Components::Sprite2D>(component_id);
                            if (sprite) {
                                if (mTexturePathBuffer.empty()) {
                                    mTexturePathBuffer = mEditorInstance.GetACCS().dependencies.texture_manager
                                        .GetTexturePath(sprite->texture);
                                }
                                if (ImGui::InputText("Texture path", &mTexturePathBuffer)) {
                                    sprite->texture = mEditorInstance.GetACCS().dependencies.texture_manager
                                        .Load(mTexturePathBuffer);
                                    mDirty = true;
                                }
                                if (ImGui::DragInt("Priority", &sprite->rendering_priority, 0.1f)) {
                                    mDirty = true;
                                }
                                if (ImGui::DragFloat("Texture width", &sprite->texture_width, 1.0f, 0.0f, 0.0f)) {
                                    mDirty = true;
                                }
                                if (ImGui::DragFloat("Texture height", &sprite->texture_height, 1.0f, 0.0f, 0.0f)) {
                                    mDirty = true;
                                }
                                if (ImGui::ColorEdit4("Tint", &sprite->colour.r)) {
                                    mDirty = true;
                                }

                                int flip = static_cast<int>(sprite->texture_flip);
                                const char* flip_names[] = {"None", "Horizontal", "Vertical"};
                                if (ImGui::Combo("Flip", &flip, flip_names, 3)) {
                                    sprite->texture_flip = static_cast<CE::Renderer::TextureFlip>(flip);
                                    mDirty = true;
                                }
                            }
                        } else {
                            ImGui::TextDisabled("This component has no specialized inspector.");
                        }

                        if (ImGui::SmallButton("Remove component")) {
                            mWorld->RemoveComponent(component_id);
                            mDirty = true;
                        }
                    }
                    ImGui::PopID();
                }

                ImGui::Separator();
                if (ImGui::Button("+ Transform")) {
                    if (!mWorld->HasComponent(mSelectedActor, "Transform")) {
                        mWorld->AddComponent(mSelectedActor, "Transform");
                        mDirty = true;
                    }
                }
                ImGui::SameLine();
                if (ImGui::Button("+ Sprite2D")) {
                    if (!mWorld->HasComponent(mSelectedActor, "Sprite2D")) {
                        mWorld->AddComponent(mSelectedActor, "Sprite2D");
                        mDirty = true;
                    }
                }

                ImGui::SeparatorText("World Preview");
                ImGui::BeginChild("##world_preview", ImVec2(0, 260), true);
                DrawWorldToWindow();
                ImGui::EndChild();

                ImGui::EndChild();
            }

            ImGui::EndTable();
        }

        ImGui::End();
    }

    std::string ACCSWorldEditor::GetWindowName() {
        std::string name = mDataPath.empty()
            ? "ACCS World Editor - No file loaded"
            : "ACCS World Editor - " + mDataPath;

        if (mDirty) {
            name += '*';
        }

        name += "###ACCSWorldEditor_";
        name += mDataPath;
        return name;
    }
}