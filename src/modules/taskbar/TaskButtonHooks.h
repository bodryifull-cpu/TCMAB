#pragma once

#include <vector>

#include "HookEngine.h"
#include "PatternScanner.h"
#include "SymbolResolver.h"
#include "TaskbarHookSpec.h"

namespace copysab {

struct TaskbarSettings;

bool InstallTaskButtonHooks(HookEngine& engine,
                            SymbolResolverCache& resolverCache,
                            PatternScanner& scanner,
                            const TaskbarSettings& settings,
                            std::vector<void*>& installedHooks);

void RemoveTaskButtonHooks(HookEngine& engine, std::vector<void*>& installedHooks);

} // namespace copysab
