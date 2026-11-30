#pragma once

#include <string>

namespace CE::Editor {
    class EditorInstance;

    namespace UI {
        // provides a standard API to draw windows
        class IWindow {
            public:
                IWindow(
                    EditorInstance& instance,
                    bool show_in_main_toolbar = true,
                    bool window_open = true
                ) : mEditorInstance(instance), mShowInMainToolbar(show_in_main_toolbar), mWindowOpen(window_open) {}
                virtual ~IWindow() = default;

                virtual std::string GetWindowName() = 0;
                virtual void Draw() = 0;
                void SetWindowOpen(bool open) { mWindowOpen = open; };
                bool IsWindowOpen() const { return mWindowOpen; };
                
                bool ShowInMainToolbar() const { return mShowInMainToolbar; }
            protected:
                bool mShowInMainToolbar = true; // NOLINT
                bool mWindowOpen = true; // NOLINT
                EditorInstance& mEditorInstance; // NOLINT
        };
    }
}