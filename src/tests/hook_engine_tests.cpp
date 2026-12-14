#include <gtest/gtest.h>

#include "HookEngine.h"

namespace copysab {

namespace {

__declspec(noinline) int __cdecl AddOriginal(int a, int b) {
    return a + b;
}

int g_hookCallCount = 0;
int (__cdecl *g_originalAdd)(int, int) = nullptr;

__declspec(noinline) int __cdecl AddDetour(int a, int b) {
    ++g_hookCallCount;
    return g_originalAdd(a, b) + 100;
}

} // namespace

TEST(HookEngine, InstallAndRemoveLocalFunction) {
    g_hookCallCount = 0;
    g_originalAdd = nullptr;

    using AddFunc = int(__cdecl*)(int, int);
    const AddFunc add = &AddOriginal;

    HookEngine engine;
    ASSERT_TRUE((engine.InstallTyped<AddFunc>(&AddOriginal, &AddDetour, &g_originalAdd)));
    ASSERT_NE(g_originalAdd, nullptr);

    EXPECT_EQ(add(2, 3), 105);
    EXPECT_EQ(g_hookCallCount, 1);

    ASSERT_TRUE(engine.Remove(&AddOriginal));

    EXPECT_EQ(add(2, 3), 5);
    EXPECT_EQ(g_hookCallCount, 1);
}

TEST(HookEngine, DestructorRemovesAllHooks) {
    g_hookCallCount = 0;
    g_originalAdd = nullptr;

    using AddFunc = int(__cdecl*)(int, int);
    const AddFunc add = &AddOriginal;

    {
        HookEngine engine;
        ASSERT_TRUE((engine.InstallTyped<AddFunc>(&AddOriginal, &AddDetour, &g_originalAdd)));
        EXPECT_EQ(add(4, 5), 109);
    }

    EXPECT_EQ(add(4, 5), 9);
    EXPECT_EQ(g_hookCallCount, 1);
}

} // namespace copysab
