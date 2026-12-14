#pragma once

#include <vector>

#include "HookEngine.h"
#include "PatternScanner.h"
#include "SymbolResolver.h"
#include "TaskbarHookSpec.h"

namespace copysab {

struct TaskbarSettings;

bool InstallTrayHooks(HookEngine& engine,
                      SymbolResolverCache& resolverCache,
                      PatternScanner& scanner,
                      const TaskbarSettings& settings,
                      std::vector<void*>& installedHooks);

void RemoveTrayHooks(HookEngine& engine, std::vector<void*>& installedHooks);

} // namespace copysab
