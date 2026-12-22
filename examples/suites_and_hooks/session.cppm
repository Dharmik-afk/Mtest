export module session;

import std;

export namespace session {

struct Tracker {
    bool active{false};
    int suite_depth{0};
    int before_each_count{0};
    int after_each_count{0};
    int child_before_each_count{0};
    int child_after_each_count{0};

    void begin_suite() noexcept {
        active = true;
        ++suite_depth;
    }

    void end_suite() noexcept {
        if (suite_depth > 0) {
            --suite_depth;
        }
        active = suite_depth > 0;
    }

    void enter_test() noexcept {
        ++before_each_count;
    }

    void leave_test() noexcept {
        ++after_each_count;
    }
};

} // namespace session
