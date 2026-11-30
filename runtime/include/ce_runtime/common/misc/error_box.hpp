#pragma once
#include <string>

void ShowError(const std::string& msg);

namespace CE::Misc {
    bool ShowErrorMessageBox(const std::string& source, const std::string& message);
}