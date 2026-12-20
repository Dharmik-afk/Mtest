export module mtest:context;

import std;
import :types;

namespace mtest::detail {

struct SectionNode {
    std::string name;
    std::vector<std::unique_ptr<SectionNode>> children;
    bool completed{false};
    bool has_uncompleted_children{false};
};

struct SectionFrame {
    SectionNode* node{nullptr};
    std::size_t next_child_idx{0};
    bool entered_child_this_pass{false};
};

} // namespace mtest::detail

export namespace mtest::detail {

using SectionObserverFn = void (*)(std::string_view test_id, std::string_view section_path) noexcept;

inline SectionObserverFn g_section_observer = nullptr;

class TestContext {
public:
    explicit TestContext(TestResult* result, std::string test_id)
        : result_(result), test_id_(std::move(test_id)) {
        root_ = std::make_unique<SectionNode>();
    }

    void begin_pass() {
        stack_.clear();
        active_names_.clear();
        root_->has_uncompleted_children = false;
        stack_.push_back(SectionFrame{
            .node = root_.get(),
            .next_child_idx = 0,
            .entered_child_this_pass = false,
        });
        notify_observer();
    }

    bool end_pass() {
        // Unwind any incomplete frames if an exception occurred mid-section.
        while (stack_.size() > 1) {
            leave_section();
        }
        if (stack_.size() == 1) {
            auto& root_frame = stack_.back();
            if (!root_frame.node->has_uncompleted_children) {
                root_frame.node->completed = true;
            }
            stack_.pop_back();
        }
        active_names_.clear();
        notify_observer();
        return !root_->completed;
    }

    bool try_enter_section(std::string_view name) {
        if (stack_.empty()) {
            return false;
        }
        auto& parent = stack_.back();
        const std::size_t idx = parent.next_child_idx++;
        if (idx == parent.node->children.size()) {
            auto node = std::make_unique<SectionNode>();
            node->name = std::string{name};
            parent.node->children.push_back(std::move(node));
        }

        SectionNode* child = parent.node->children[idx].get();
        if (child->completed) {
            return false;
        }
        if (parent.entered_child_this_pass) {
            parent.node->has_uncompleted_children = true;
            return false;
        }

        parent.entered_child_this_pass = true;
        child->has_uncompleted_children = false;
        stack_.push_back(SectionFrame{
            .node = child,
            .next_child_idx = 0,
            .entered_child_this_pass = false,
        });
        active_names_.emplace_back(name);
        notify_observer();
        return true;
    }

    void leave_section() {
        if (stack_.size() <= 1) {
            return;
        }
        const auto frame = stack_.back();
        stack_.pop_back();
        if (!frame.node->has_uncompleted_children) {
            frame.node->completed = true;
        } else {
            stack_.back().node->has_uncompleted_children = true;
        }
        if (!frame.node->completed) {
            stack_.back().node->has_uncompleted_children = true;
        }
        if (!active_names_.empty()) {
            active_names_.pop_back();
        }
        notify_observer();
    }

    void record_pass() noexcept {
        if (result_ != nullptr) {
            ++result_->assertions_passed;
        }
    }

    void record_failure(AssertionFailure failure) {
        if (result_ != nullptr) {
            if (!active_names_.empty() && failure.message.empty()) {
                failure.message = "in section '" + joined_section_path() + "'";
            }
            ++result_->assertions_failed;
            result_->status = TestStatus::failed;
            result_->failures.push_back(std::move(failure));
        }
    }

    void add_log(std::string msg) {
        if (result_ != nullptr) {
            result_->logs.push_back(std::move(msg));
        }
    }

    std::string joined_section_path() const {
        std::string out;
        for (std::size_t i = 0; i < active_names_.size(); ++i) {
            if (i > 0) {
                out += " / ";
            }
            out += active_names_[i];
        }
        return out;
    }

private:
    void notify_observer() const noexcept {
        if (g_section_observer != nullptr) {
            const std::string path = joined_section_path();
            g_section_observer(test_id_, path);
        }
    }

    TestResult* result_;
    std::string test_id_;
    std::unique_ptr<SectionNode> root_;
    std::vector<SectionFrame> stack_;
    std::vector<std::string> active_names_;
};

inline thread_local TestContext* g_active_context = nullptr;

class ActiveContextScope {
public:
    explicit ActiveContextScope(TestContext* ctx) noexcept : prev_(g_active_context) {
        g_active_context = ctx;
    }
    ~ActiveContextScope() {
        g_active_context = prev_;
    }
    ActiveContextScope(const ActiveContextScope&) = delete;
    ActiveContextScope& operator=(const ActiveContextScope&) = delete;

private:
    TestContext* prev_;
};

class SectionGuard {
public:
    explicit SectionGuard(std::string_view name)
        : entered_(g_active_context != nullptr && g_active_context->try_enter_section(name)) {}

    ~SectionGuard() {
        if (entered_ && g_active_context != nullptr) {
            g_active_context->leave_section();
        }
    }

    SectionGuard(const SectionGuard&) = delete;
    SectionGuard& operator=(const SectionGuard&) = delete;

    explicit operator bool() const noexcept {
        return entered_;
    }

private:
    bool entered_;
};

} // namespace mtest::detail

export namespace mtest {

inline bool section(StringView name) {
    return detail::g_active_context != nullptr && detail::g_active_context->try_enter_section(name);
}

template <typename Fn>
    requires std::invocable<Fn&>
void section(StringView name, Fn&& fn) {
    detail::SectionGuard guard{name};
    if (static_cast<bool>(guard)) {
        std::invoke(std::forward<Fn>(fn));
    }
}

inline void info(StringView message) {
    if (detail::g_active_context != nullptr) {
        detail::g_active_context->add_log(std::string{message});
    }
}

template <typename... Args>
    requires (sizeof...(Args) > 0)
inline void info(std::format_string<Args...> fmt, Args&&... args) {
    if (detail::g_active_context != nullptr) {
        detail::g_active_context->add_log(std::format(fmt, std::forward<Args>(args)...));
    }
}

} // namespace mtest
