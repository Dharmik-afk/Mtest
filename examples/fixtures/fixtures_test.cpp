import mtest;
import ledger;
import std;

using namespace mtest;

namespace {

struct AccountFixture {
    ledger::Account checking{10'000};
    ledger::Account savings{25'000};

    int total_balance_cents() const noexcept {
        return checking.balance_cents() + savings.balance_cents();
    }
};

int g_active_fixture_runs = 0;

const Suite fixtures_suite("fixtures_example", "[fixtures]", [] {
    before_each([] {
        ++g_active_fixture_runs;
    });

    after_each([] {
        --g_active_fixture_runs;
    });

    after_all([] {
        expect_eq(g_active_fixture_runs, 0);
    });

    test("deduced fixture parameter constructs fresh instance", [](AccountFixture& f) {
        expect_eq(g_active_fixture_runs, 1);
        expect_eq(f.total_balance_cents(), 35'000);

        f.checking.deposit(5'000);
        f.savings.withdraw(2'500);
        expect_eq(f.checking.balance_cents(), 15'000);
        expect_eq(f.savings.balance_cents(), 22'500);
        expect_eq(f.checking.tx_count(), 1);
    });

    test("each test receives isolated fixture state", [](AccountFixture& f) {
        expect_eq(f.checking.balance_cents(), 10'000);
        expect_eq(f.savings.balance_cents(), 25'000);
        expect_eq(f.checking.tx_count(), 0);
        expect_throws<std::runtime_error>([&] {
            f.checking.withdraw(50'000);
        });
    });

    test<AccountFixture>("explicit fixture overload supports generic lambdas", "[explicit]", [](auto& f) {
        expect_eq(g_active_fixture_runs, 1);
        f.checking.withdraw(4'000);
        f.savings.deposit(4'000);
        expect_eq(f.total_balance_cents(), 35'000);
    });
});

} // namespace
