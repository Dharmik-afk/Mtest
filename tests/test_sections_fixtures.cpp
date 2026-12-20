// Include AFTER `import mtest;` and enable opt-in short macro aliases.
import mtest;
import std;

#define MTEST_SHORT_MACROS
#include <mtest/macros.hpp>

SUITE_BEGIN("sections_and_short_macros")

TEST_CASE("nested Catch2-style sections isolate local state", "[sections]") {
    std::vector<int> items{1, 2};
    REQUIRE(items.size() == 2uz);

    SECTION("push_back grows vector") {
        items.push_back(3);
        EXPECT_EQ(items.size(), 3uz);

        SECTION("nested push_back") {
            items.push_back(4);
            EXPECT_EQ(items.size(), 4uz);
        }

        SECTION("nested pop_back") {
            items.pop_back();
            EXPECT_EQ(items.size(), 2uz);
        }
    }

    SECTION("clear empties vector") {
        items.clear();
        EXPECT(items.empty());
    }
}

TEST_CASE("functional section API works without macros") {
    int x = 10;
    mtest::section("branch A", [&] {
        x += 5;
        mtest::expect_eq(x, 15);
    });
    mtest::section("branch B", [&] {
        x -= 3;
        mtest::expect_eq(x, 7);
    });
}

SUITE_END()

namespace {

int g_leaf_visits = 0;

const mtest::suite section_leaf_audit("section_leaf_audit", [](mtest::suite_builder& s) {
    s.before_all([] {
        g_leaf_visits = 0;
    });

    s.after_all([] {
        mtest::expect_eq(g_leaf_visits, 3);
    });

    s.test("visits all 3 leaf sections", [] {
        int local_val = 1;
        mtest::section("outer", [&] {
            local_val += 10;
            mtest::expect_eq(local_val, 11);

            mtest::section("leaf 1", [&] {
                ++g_leaf_visits;
                mtest::expect_eq(local_val, 11);
            });

            mtest::section("leaf 2", [&] {
                ++g_leaf_visits;
                mtest::expect_eq(local_val, 11);
            });
        });

        mtest::section("sibling leaf 3", [&] {
            ++g_leaf_visits;
            mtest::expect_eq(local_val, 1);
        });
    });
});

} // namespace
