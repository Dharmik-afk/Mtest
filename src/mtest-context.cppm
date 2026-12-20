export module mtest:context;

import std;
import :types;

namespace mtest::detail {

struct section_node {
    std::string name;
    std::vector<std::unique_ptr<section_node>> children;
    bool completed{false};
    bool has_uncompleted_children{false};
};

struct section_frame {
    section_node* node{nullptr};
    std::size_t next_child_idx{0};
    bool entered_child_this_pass{false};
};

} // namespace mtest::detail

export namespace mtest::detail {

using section_observer_fn = void (*)(std::string_view test_id, std::string_view section_path) noexcept;

inline section_observer_fn g_section_observer = nullptr;

class test_context {
public:
    explicit test_context(test_result* result, std::string test_id)
        : result_(result), test_id_(std::move(test_id)) {
        root_ = std::make_unique<section_node>();
    }

    void begin_pass() {
        stack_.clear();
        active_names_.clear();
        root_->has_uncompleted_children = false;
        stack_.push_back(section_frame{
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
            auto node = std::make_unique<section_node>();
            node->name = std::string{name};
            parent.node->children.push_back(std::move(node));
        }

        section_node* child = parent.node->children[idx].get();
        if (child->completed) {
            return false;
        }
        if (parent.entered_child_this_pass) {
            parent.node->has_uncompleted_children = true;
            return false;
        }

        parent.entered_child_this_pass = true;
        child->has_uncompleted_children = false;
        stack_.push_back(section_frame{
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

    void record_failure(assertion_failure failure) {
        if (result_ != nullptr) {
            if (!active_names_.empty() && failure.message.empty()) {
                failure.message = "in section '" + joined_section_path() + "'";
            }
            ++result_->assertions_failed;
            result_->status = test_status::failed;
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

    test_result* result_;
    std::string test_id_;
    std::unique_ptr<section_node> root_;
    std::vector<section_frame> stack_;
    std::vector<std::string> active_names_;
};

inline thread_local test_context* g_active_context = nullptr;

class active_context_scope {
public:
    explicit active_context_scope(test_context* ctx) noexcept : prev_(g_active_context) {
        g_active_context = ctx;
    }
    ~active_context_scope() {
        g_active_context = prev_;
    }
    active_context_scope(const active_context_scope&) = delete;
    active_context_scope& operator=(const active_context_scope&) = delete;

private:
    test_context* prev_;
};

class section_guard {
public:
    explicit section_guard(std::string_view name)
        : entered_(g_active_context != nullptr && g_active_context->try_enter_section(name)) {}

    ~section_guard() {
        if (entered_ && g_active_context != nullptr) {
            g_active_context->leave_section();
        }
    }

    section_guard(const section_guard&) = delete;
    section_guard& operator=(const section_guard&) = delete;

    explicit operator bool() const noexcept {
        return entered_;
    }

private:
    bool entered_;
};

} // namespace mtest::detail

export namespace mtest {

inline bool section(string_view name) {
    return detail::g_active_context != nullptr && detail::g_active_context->try_enter_section(name);
}

template <typename Fn>
    requires std::invocable<Fn&>
void section(string_view name, Fn&& fn) {
    detail::section_guard guard{name};
    if (static_cast<bool>(guard)) {
        std::invoke(std::forward<Fn>(fn));
    }
}

inline void info(string_view message) {
    if (detail::g_active_context != nullptr) {
        detail::g_active_context->add_log(std::string{message});
    }
}

} // namespace mtest
