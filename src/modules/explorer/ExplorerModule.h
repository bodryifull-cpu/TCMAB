#pragma once

namespace copysab {

struct ExplorerSettings {
    bool classicContextMenu = true;
};

bool InitializeExplorerModule(const ExplorerSettings& settings);

void ShutdownExplorerModule();

bool ApplyExplorerSettings(const ExplorerSettings& settings);

} // namespace copysab
