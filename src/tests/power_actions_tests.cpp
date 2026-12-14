#include <gtest/gtest.h>

#include "PowerActions.h"

namespace copysab {

// EnableShutdownPrivilege may succeed or fail depending on the process token,
// but it must never crash or throw.
TEST(PowerActions, EnableShutdownPrivilegeDoesNotCrash) {
    EXPECT_NO_THROW({
        [[maybe_unused]] const bool result = EnableShutdownPrivilege();
    });
}

} // namespace copysab
