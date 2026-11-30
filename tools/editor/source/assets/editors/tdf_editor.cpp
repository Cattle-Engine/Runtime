#include <cstddef>
#include <exception>
#include <memory>
#include <utility>

#include <imgui.h>
#include <imgui_stdlib.h>
#include <string>

#include "ce_editor/editor.hpp"
#include "ce_editor/assets/editors/tdf_editor.hpp"
#include "ce_runtime/common/fs/ifile_stream.hpp"
#include "ce_common/tdf.hpp"

namespace CE::Editor::Assets {
    namespace {
            CE::TDF MakeTDFValue(enum CE::TDF::Type type) {
                using Type = enum CE::TDF::Type;

                switch (type) {
                    case Type::Null:   return nullptr;
                    case Type::Bool:   return false;
                    case Type::Int32:  return static_cast<int32_t>(0);
                    case Type::UInt32: return static_cast<uint32_t>(0);
                    case Type::Int64:  return static_cast<int64_t>(0);
                    case Type::UInt64: return static_cast<uint64_t>(0);
                    case Type::Float:  return 0.0f;
                    case Type::Double: return 0.0;
                    case Type::String: return std::string{};
                    case Type::Bytes:  return CE::TDF::Bytes{};
                    case Type::Object: return CE::TDF::MakeObject();
                    case Type::Array:  return CE::TDF::MakeArray();
                }

                return nullptr;
            }

            void DrawTypeSelector(CE::TDF& value) {
                using Type = enum CE::TDF::Type;

                if (ImGui::BeginCombo("##type", CE::TDF::TypeName(value.Type()))) {
                    for (int i = 0; i <= static_cast<int>(Type::Array); ++i) {
                        Type type = static_cast<Type>(i);
                        bool selected = value.Type() == type;

                        if (ImGui::Selectable(CE::TDF::TypeName(type), selected)) {
                            if (!selected)
                                value = MakeTDFValue(type);
                        }

                        if (selected)
                            ImGui::SetItemDefaultFocus();
                    }

                    ImGui::EndCombo();
                }
            }

            void DrawPrimitive(CE::TDF& value) {
                using Type = enum CE::TDF::Type;

                switch (value.Type()) {
                    case Type::Null:
                        ImGui::TextDisabled("null");
                        break;

                    case Type::Bool:
                        ImGui::Checkbox("##value", &value.Get<bool>());
                        break;

                    case Type::Int32:
                        ImGui::InputScalar("##value", ImGuiDataType_S32, &value.Get<int32_t>());
                        break;

                    case Type::UInt32:
                        ImGui::InputScalar("##value", ImGuiDataType_U32, &value.Get<uint32_t>());
                        break;

                    case Type::Int64:
                        ImGui::InputScalar("##value", ImGuiDataType_S64, &value.Get<int64_t>());
                        break;

                    case Type::UInt64:
                        ImGui::InputScalar("##value", ImGuiDataType_U64, &value.Get<uint64_t>());
                        break;

                    case Type::Float:
                        ImGui::InputFloat("##value", &value.Get<float>());
                        break;

                    case Type::Double:
                        ImGui::InputDouble("##value", &value.Get<double>());
                        break;

                    case Type::String:
                        ImGui::InputText("##value", &value.Get<std::string>());
                        break;

                    case Type::Bytes: {
                        auto& bytes = value.Get<CE::TDF::Bytes>();

                        ImGui::TextDisabled("%zu bytes", bytes.size());

                        for (size_t i = 0; i < bytes.size(); ++i) {
                            ImGui::PushID(static_cast<int>(i));
                            ImGui::SetNextItemWidth(55.0f);
                            ImGui::InputScalar("##byte", ImGuiDataType_U8, &bytes[i]);

                            if (i + 1 < bytes.size())
                                ImGui::SameLine();

                            ImGui::PopID();
                        }
                        break;
                    }

                    default:
                        break;
                }
            }

            bool DrawTDFNode(const char* label, CE::TDF& value, bool allowDelete = true) {
                using Type = enum CE::TDF::Type;

                bool is_container = value.IsObject() || value.IsArray();

                bool expanded = true;

                if (is_container) {
                    ImGuiTreeNodeFlags flags =
                        ImGuiTreeNodeFlags_SpanAvailWidth |
                        ImGuiTreeNodeFlags_DefaultOpen;

                    expanded = ImGui::TreeNodeEx("##node", flags, "%s", label);
                } else {
                    ImGui::AlignTextToFramePadding();
                    ImGui::TextUnformatted(label);
                }

                if (is_container || value.Type() != Type::Null)
                    ImGui::SameLine();

                ImGui::SetNextItemWidth(115.0f);
                DrawTypeSelector(value);

                if (allowDelete) {
                    ImGui::SameLine();

                    if (ImGui::SmallButton("x"))
                        return true;
                }

                if (!is_container) {
                    ImGui::SameLine();
                    ImGui::SetNextItemWidth(-1.0f);
                    DrawPrimitive(value);
                    return false;
                }

                if (!expanded)
                    return false;

                if (value.IsObject()) {
                    auto& object = value.Get<CE::TDF::Object>();

                    ImGui::Indent();

                    for (auto it = object.begin(); it != object.end();) {
                        auto current = it++;

                        ImGui::PushID(current->first.c_str());

                        if (DrawTDFNode(current->first.c_str(), current->second))
                            object.erase(current);

                        ImGui::PopID();
                    }

                    ImGui::Separator();

                    static std::string new_key;

                    ImGui::SetNextItemWidth(180.0f);
                    ImGui::InputText("##new_key", &new_key);

                    ImGui::SameLine();

                    if (ImGui::Button("+ Add member") && !new_key.empty()) {
                        object.try_emplace(new_key, nullptr);
                        new_key.clear();
                    }

                    ImGui::Unindent();
                } else {
                    auto& array = value.Get<CE::TDF::Array>();

                    ImGui::Indent();

                    for (size_t i = 0; i < array.size();) {
                        ImGui::PushID(static_cast<int>(i));

                        std::string index_label = "[" + std::to_string(i) + "]";

                        bool remove = DrawTDFNode(index_label.c_str(), array[i]);

                        ImGui::PopID();

                        if (remove) {
                            array.erase(array.begin() + static_cast<size_t>(i)); // NOLINT
                        } else {
                            ++i;
                        }
                    }

                    ImGui::Separator();

                    if (ImGui::Button("+ Add element"))
                        array.emplace_back(nullptr);

                    ImGui::Unindent();
                }

                ImGui::TreePop();
                return false;
            }
        }


    std::string TDFEditor::GetWindowName() {
        if (mTDFPath.empty()) return "TDF Editor - No file loaded";
        return "TDF Editor - " + mTDFPath;
    }

    void TDFEditor::Open(std::string_view vfs_path) {
        if (!mEditorInstance.GetVFS().FileExists(vfs_path)) {
            ShowEditorErrorBox("TDF file does not exist: " + std::string(vfs_path));
            mWindowOpen = false;
            return;
        }

        auto file = mEditorInstance.GetVFS().OpenFile(vfs_path);
        if (!file) {
            mWindowOpen = false;
            ShowEditorErrorBox("Failed to open TDF file: " + std::string(vfs_path));
            return;
        }
        mStream = std::make_unique<Common::FS::VFS::IStream>(std::move(file));
        try {
            mRootNode = TDF::Read(*mStream);
        } catch (const std::exception& e) {
            mWindowOpen = false;
            ShowEditorErrorBox("TDF file error: " + std::string(e.what()));
            return;
        }
    }

    void TDFEditor::Close() {
        mWindowOpen = false;
        mStream.reset();
    }


    void TDFEditor::Draw() {
        if (!mWindowOpen)
            return;

        if (ImGui::Begin(GetWindowName().c_str(), &mWindowOpen)) {
            DrawTDFNode("Root", mRootNode, false);
        }

        ImGui::End();
    }
}