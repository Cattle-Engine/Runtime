#pragma once

#include <array>
#include <string_view>
#include <span>

#include "ce_editor/editor.hpp"
#include "ce_runtime/input/input_binder.hpp"
#include "ce_runtime/input/keyboard.hpp"

namespace CE::Editor::Keybinds {
    using Input::Bindings::Binding;

    struct KeyBindAction {
        std::string_view name;
        std::span<const Input::Bindings::Binding> default_bindings;
        void (*action)(CE::Editor::EditorInstance&);
    };

    constexpr std::array<Binding, 2> kUndoBindings{{
        Input::KeyboardKeys::KEY_Z,
        Input::KeyboardKeys::KEY_LEFT_CONTROL,
    },};

    constexpr std::array<Binding, 2> kRedoBindings{{
        Input::KeyboardKeys::KEY_Y,
        Input::KeyboardKeys::KEY_LEFT_CONTROL,
    },};

    constexpr std::array<Binding, 2> kSaveBindings{{
        Input::KeyboardKeys::KEY_S,
        Input::KeyboardKeys::KEY_LEFT_CONTROL,
    },};

    constexpr std::array<KeyBindAction, 3> kKeyBindActions{{
        { // NOTE: If ce.undo OR ce.redo is renamed you MUST update it in the EditorInstance::OnLogic for it to handle the buffering of inputs
            "ce.undo",
            kUndoBindings,
            [](CE::Editor::EditorInstance& editor) {
                auto project = editor.GetProject();

                if (project) project->GetUndoRedoSys().Undo();
            },
        },
        { // 
            "ce.redo",
            kRedoBindings,
            [](CE::Editor::EditorInstance& editor) {
                auto project = editor.GetProject();

                if (project) project->GetUndoRedoSys().Redo();
            },
        },
        {
            "ce.save",
            kSaveBindings,
            [](CE::Editor::EditorInstance& editor) {
                editor.GetAssetEditorManager().SaveCurrentFocusedEditor();
            },
        },
    },};

    inline void RegisterDefaultBindings(Input::Bindings::BindingManager& manager) {
        for (const auto& keybind : kKeyBindActions) {
            for (const auto& binding : keybind.default_bindings) {
                manager.AddBinding(std::string(keybind.name), binding);
            }
        }
    }
}
