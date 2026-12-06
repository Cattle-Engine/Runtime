#pragma once

#include <string>
#include <optional>

#include "ce_editor/ui/toolbar.hpp"

namespace CE::Editor {
    class EditorInstance;

    namespace UI {
        // provides a standard API to draw windows
        class IWindow {
            public:
                IWindow(
                    EditorInstance& instance,
                    bool window_open = true
                ) : mEditorInstance(instance),
                    mWindowOpen(window_open) {}

                virtual ~IWindow() = default;

                virtual std::string GetWindowName() = 0;
                virtual void Draw() = 0;

                virtual std::optional<ToolbarEntry> GetToolbarEntry() const {
                    return std::nullopt;
                }
                
                void SetWindowOpen(bool open) { mWindowOpen = open; }
                bool IsWindowOpen() const { return mWindowOpen; }
            protected:
                bool mWindowOpen = true;
                EditorInstance& mEditorInstance;
        };
    }
}