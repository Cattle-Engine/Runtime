#pragma once

#include <string>

namespace CE::Editor {
	enum class ToolbarMenu {
		None,
		File,
		Edit,
		View,
		// Tools,
		// Window,
	};

    struct ToolbarEntry {
        ToolbarMenu menu = ToolbarMenu::None;
        std::string category;
        std::string display_name;
    };

	class EditorInstance;
	namespace UI {
		// draws an imgui toolbar at the top of the viewport
		class MainViewPortToolBar {
		public:
			MainViewPortToolBar(EditorInstance& instance) : mInstance(instance) {}

			void Draw();
		private:
			EditorInstance& mInstance;
		};
	}
}
