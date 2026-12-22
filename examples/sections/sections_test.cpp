import mtest;
import cart;
import std;

using namespace mtest;

namespace {

int g_leaf_visits = 0;

const Suite sections_suite("sections_example", "[sections]", [] {
    test("nested sections isolate local cart state per leaf path", [] {
        cart::ShoppingCart bag;
        bag.add_item("notebook", 1'500);
        bag.add_item("pen", 500, 2);
        require_eq(bag.item_count(), 2uz);
        require_eq(bag.total_cents(), 2'500);

        section("adding an item modifies only this branch", [&] {
            bag.add_item("eraser", 300);
            expect_eq(bag.item_count(), 3uz);
            expect_eq(bag.total_cents(), 2'800);

            section("applying 10 percent discount", [&] {
                bag.apply_discount_percent(10);
                expect_eq(bag.total_cents(), 2'520);
            });

            section("applying 50 percent discount", [&] {
                bag.apply_discount_percent(50);
                expect_eq(bag.total_cents(), 1'400);
            });
        });

        section("clearing the cart starts from original two items", [&] {
            expect_eq(bag.item_count(), 2uz);
            bag.clear();
            expect(bag.empty());
            expect_eq(bag.total_cents(), 0);
        });
    });

    Suite("leaf_execution_audit", [] {
        before_all([] {
            g_leaf_visits = 0;
        });

        after_all([] {
            expect_eq(g_leaf_visits, 3);
        });

        test("replays setup once per leaf section", [] {
            int local_counter = 10;

            section("branch_one", [&] {
                local_counter += 5;
                section("leaf_a", [&] {
                    ++g_leaf_visits;
                    expect_eq(local_counter, 15);
                });
                section("leaf_b", [&] {
                    ++g_leaf_visits;
                    expect_eq(local_counter, 15);
                });
            });

            section("branch_two", [&] {
                ++g_leaf_visits;
                expect_eq(local_counter, 10);
            });
        });
    });
});

} // namespace
