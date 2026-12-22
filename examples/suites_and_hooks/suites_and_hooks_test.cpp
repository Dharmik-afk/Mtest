import mtest;
import session;
import std;

using namespace mtest;

namespace {

session::Tracker g_tracker{};
int g_standalone_flag = 0;

const Suite session_suite("session", "[lifecycle]", [] {
    before_all([] {
        g_tracker.begin_suite();
    });

    after_all([] {
        expect_eq(g_tracker.before_each_count, g_tracker.after_each_count);
        g_tracker.end_suite();
        expect(!g_tracker.active);
    });

    before_each([] {
        g_tracker.enter_test();
    });

    after_each([] {
        g_tracker.leave_test();
    });

    test("suite hooks initialize active state", "[smoke]", [] {
        expect(g_tracker.active);
        expect_ge(g_tracker.before_each_count, 1);
        info("before_each_count={}", g_tracker.before_each_count);
    });

    Suite("nested", "[child]", [] {
        before_each([] {
            ++g_tracker.child_before_each_count;
        });

        after_each([] {
            ++g_tracker.child_after_each_count;
        });

        after_all([] {
            expect_eq(g_tracker.child_before_each_count, g_tracker.child_after_each_count);
        });

        test("inherits parent hooks and composes suite name", [] {
            expect(g_tracker.active);
            expect_ge(g_tracker.before_each_count, 1);
            expect_ge(g_tracker.child_before_each_count, 1);
            info("nested child_before_each_count={}", g_tracker.child_before_each_count);
        });
    });

    test("metadata skip example", TestOptions{.tags = {"pending"}, .skip = true, .skip_reason = "waiting on external service"}, [] {
        fail("skipped tests must not execute");
    });
});

// Unnamed file-level test group (supports before_each/after_each as well)
const Tests standalone_group = [] {
    before_each([] {
        g_standalone_flag = 42;
    });

    after_each([] {
        g_standalone_flag = 0;
    });

    test("unnamed Tests group runs hooks", "[standalone]", [] {
        expect_eq(g_standalone_flag, 42);
    });
};

// Single namespace-scope standalone tests outside any Suite/Tests
const auto single_standalone = test("single namespace-scope test", "[standalone]", [] {
    expect_eq(g_standalone_flag, 0);
});

const auto runtime_skip_demo = test("runtime skip example", "[pending]", [] {
    const bool external_service_ready = false;
    if (!external_service_ready) {
        skip("external service not configured");
    }
    expect(external_service_ready);
});

} // namespace
