export module mtest:registry;

import std;
import :types;
import :format;
import :assertions;

export namespace mtest::detail::suite_fallback {

consteval string_view mtest_active_suite() noexcept {
    return {};
}

} // namespace mtest::detail::suite_fallback

export namespace mtest {

template <typename... Ts>
struct type_list {};

} // namespace mtest

namespace mtest::detail {

template <typename T>
concept tuple_like_non_range =
    (!std::ranges::input_range<const T&>) &&
    requires { std::tuple_size<std::remove_cvref_t<T>>::value; };

template <typename Fn, typename Param>
void invoke_param_fn(Fn& fn, const Param& param) {
    if constexpr (std::invocable<Fn&, const Param&>) {
        fn(param);
    } else {
        std::apply([&](const auto&... args) { fn(args...); }, param);
    }
}

inline std::vector<std::string> parse_tag_spec(std::string_view spec) {
    std::vector<std::string> tags;
    std::size_t i = 0;
    while (i < spec.size()) {
        if (spec[i] == '[' || spec[i] == ',' || spec[i] == ' ' || spec[i] == '\t') {
            ++i;
            continue;
        }
        std::size_t end = i;
        while (end < spec.size() && spec[end] != ']' && spec[end] != ',') {
            ++end;
        }
        std::string_view tok = spec.substr(i, end - i);
        while (!tok.empty() && (tok.back() == ' ' || tok.back() == '\t')) {
            tok.remove_suffix(1);
        }
        if (!tok.empty()) {
            tags.emplace_back(tok);
        }
        i = end + (end < spec.size() ? 1 : 0);
    }
    return tags;
}

} // namespace mtest::detail

export namespace mtest::detail {

class unique_task {
public:
    unique_task() = default;

    template <typename Fn>
        requires (!std::same_as<std::remove_cvref_t<Fn>, unique_task> && std::invocable<std::remove_cvref_t<Fn>&>)
    unique_task(Fn&& fn)
        : impl_(std::make_unique<model<std::remove_cvref_t<Fn>>>(std::forward<Fn>(fn))) {}

    void operator()() const {
        if (impl_) {
            impl_->invoke();
        }
    }

    explicit operator bool() const noexcept {
        return impl_ != nullptr;
    }

private:
    struct concept_t {
        virtual ~concept_t() = default;
        virtual void invoke() = 0;
    };

    template <typename Fn>
    struct model final : concept_t {
        explicit model(Fn&& fn) : fn_(std::move(fn)) {}
        explicit model(const Fn& fn) : fn_(fn) {}
        void invoke() override {
            fn_();
        }
        Fn fn_;
    };

    std::unique_ptr<concept_t> impl_;
};

struct suite_record {
    std::string name;
    suite_options options;
    std::vector<unique_task> before_all;
    std::vector<unique_task> after_all;
    std::vector<unique_task> before_each;
    std::vector<unique_task> after_each;
};

struct test_entry {
    test_metadata metadata;
    unique_task fn;
    std::optional<std::size_t> suite_index;
};

class registry {
public:
    static registry& instance() {
        static registry inst;
        return inst;
    }

    std::size_t add_suite(std::string name, suite_options opts) {
        suites_.push_back(suite_record{
            .name = std::move(name),
            .options = std::move(opts),
        });
        return suites_.size() - 1;
    }

    suite_record& get_suite(std::size_t idx) {
        return suites_.at(idx);
    }

    const suite_record& get_suite(std::size_t idx) const {
        return suites_.at(idx);
    }

    void add_test(
        std::string name,
        std::string suite_name,
        test_options opts,
        source_location loc,
        unique_task fn,
        std::optional<std::size_t> suite_idx = std::nullopt) {
        if (suite_idx.has_value()) {
            const auto& sr = suites_.at(*suite_idx);
            if (suite_name.empty()) {
                suite_name = sr.name;
            }
            for (const auto& t : sr.options.tags) {
                opts.tags.push_back(t);
            }
            if (sr.options.skip && !opts.skip) {
                opts.skip = true;
                opts.skip_reason = sr.options.skip_reason;
            }
        }

        std::string base_id = suite_name.empty() ? name : (suite_name + "::" + name);
        auto& count = id_counts_[base_id];
        ++count;
        std::string unique_id = count == 1 ? base_id : (base_id + " #" + std::to_string(count));

        tests_.push_back(test_entry{
            .metadata = test_metadata{
                .id = std::move(unique_id),
                .name = std::move(name),
                .suite = std::move(suite_name),
                .tags = std::move(opts.tags),
                .location = loc,
                .is_skipped = opts.skip,
                .skip_reason = std::move(opts.skip_reason),
                .is_constexpr = opts.is_constexpr,
            },
            .fn = std::move(fn),
            .suite_index = suite_idx,
        });
    }

    std::span<const test_entry> tests() const noexcept {
        return tests_;
    }

    std::span<const suite_record> suites() const noexcept {
        return suites_;
    }

private:
    registry() = default;

    std::vector<suite_record> suites_;
    std::vector<test_entry> tests_;
    std::unordered_map<std::string, std::size_t> id_counts_;
};

template <typename Fn>
consteval int verify_consteval() {
    Fn{}();
    return 0;
}

template <auto Fn>
consteval int verify_consteval_nttp() {
    Fn();
    return 0;
}

inline test_options make_test_options() {
    return {};
}

inline test_options make_test_options(string_view tag_spec) {
    test_options opts;
    opts.tags = parse_tag_spec(tag_spec);
    return opts;
}

inline test_options make_test_options(test_options opts) {
    return opts;
}

template <typename Arg>
decltype(auto) make_params(Arg&& arg) {
    using U = std::remove_cvref_t<Arg>;
    if constexpr (std::ranges::input_range<const U&> || tuple_like_non_range<U>) {
        return std::forward<Arg>(arg);
    } else {
        return std::array<U, 1>{std::forward<Arg>(arg)};
    }
}

template <typename First, typename Second, typename... Rest>
auto make_params(First&& first, Second&& second, Rest&&... rest) {
    using F = std::remove_cvref_t<First>;
    if constexpr (std::same_as<F, std::remove_cvref_t<Second>> &&
                  (std::same_as<F, std::remove_cvref_t<Rest>> && ...)) {
        return std::array<F, 2 + sizeof...(Rest)>{
            std::forward<First>(first),
            std::forward<Second>(second),
            std::forward<Rest>(rest)...};
    } else {
        return std::tuple<F, std::remove_cvref_t<Second>, std::remove_cvref_t<Rest>...>{
            std::forward<First>(first),
            std::forward<Second>(second),
            std::forward<Rest>(rest)...};
    }
}

template <typename Params, typename Fn>
void register_parameterized(
    std::string_view base_name,
    std::string_view suite_name,
    Params&& params,
    Fn&& fn,
    test_options opts,
    source_location loc,
    std::optional<std::size_t> suite_idx = std::nullopt) {
    using P = std::remove_cvref_t<Params>;
    using F = std::remove_cvref_t<Fn>;
    auto shared_fn = std::make_shared<F>(std::forward<Fn>(fn));

    if constexpr (std::ranges::input_range<const P&>) {
        std::size_t idx = 0;
        for (const auto& elem : params) {
            using E = std::remove_cvref_t<decltype(elem)>;
            std::string case_name = std::string{base_name} + " [" + std::to_string(idx) + ": " + stringify(elem) + "]";
            registry::instance().add_test(
                std::move(case_name),
                std::string{suite_name},
                opts,
                loc,
                unique_task{[shared_fn, val = E(elem)]() { invoke_param_fn(*shared_fn, val); }},
                suite_idx);
            ++idx;
        }
    } else if constexpr (tuple_like_non_range<P>) {
        constexpr std::size_t N = std::tuple_size_v<P>;
        [&]<std::size_t... Is>(std::index_sequence<Is...>) {
            (([&] {
                const auto& elem = std::get<Is>(params);
                using E = std::remove_cvref_t<decltype(elem)>;
                std::string case_name = std::string{base_name} + " [" + std::to_string(Is) + ": " + stringify(elem) + "]";
                registry::instance().add_test(
                    std::move(case_name),
                    std::string{suite_name},
                    opts,
                    loc,
                    unique_task{[shared_fn, val = E(elem)]() { invoke_param_fn(*shared_fn, val); }},
                    suite_idx);
            }()), ...);
        }(std::make_index_sequence<N>{});
    }
}

template <typename... Ts, typename Fn>
void register_typed(
    std::string_view base_name,
    std::string_view suite_name,
    type_list<Ts...>,
    Fn&& fn,
    test_options opts,
    source_location loc,
    std::optional<std::size_t> suite_idx = std::nullopt) {
    using F = std::remove_cvref_t<Fn>;
    auto shared_fn = std::make_shared<F>(std::forward<Fn>(fn));
    (([&] {
        std::string case_name = std::string{base_name} + " <" + std::string{type_name<Ts>()} + ">";
        registry::instance().add_test(
            std::move(case_name),
            std::string{suite_name},
            opts,
            loc,
            unique_task{[shared_fn]() { shared_fn->template operator()<Ts>(); }},
            suite_idx);
    }()), ...);
}

struct constexpr_test_tag {};
struct parameterized_test_tag {};
struct typed_test_tag {};

struct auto_registrar {
    template <typename Fn>
    auto_registrar(
        string_view name,
        string_view suite_name,
        test_options opts,
        source_location loc,
        Fn&& fn) {
        registry::instance().add_test(
            std::string{name},
            std::string{suite_name},
            std::move(opts),
            loc,
            unique_task{std::forward<Fn>(fn)});
    }

    template <typename Fn>
        requires (std::is_empty_v<std::remove_cvref_t<Fn>> &&
                  std::is_default_constructible_v<std::remove_cvref_t<Fn>> &&
                  requires { std::remove_cvref_t<Fn>{}(); })
    auto_registrar(
        constexpr_test_tag,
        string_view name,
        string_view suite_name,
        test_options opts,
        source_location loc,
        Fn&&) {
        using F = std::remove_cvref_t<Fn>;
        (void)verify_consteval<F>();
        opts.is_constexpr = true;
        registry::instance().add_test(
            std::string{name},
            std::string{suite_name},
            std::move(opts),
            loc,
            unique_task{[] { F{}(); }});
    }

    template <typename Params, typename Fn>
    auto_registrar(
        parameterized_test_tag,
        string_view name,
        string_view suite_name,
        test_options opts,
        source_location loc,
        Params&& params,
        Fn&& fn) {
        register_parameterized(
            name,
            suite_name,
            std::forward<Params>(params),
            std::forward<Fn>(fn),
            std::move(opts),
            loc);
    }

    template <typename... Ts, typename Fn>
    auto_registrar(
        typed_test_tag,
        string_view name,
        string_view suite_name,
        test_options opts,
        source_location loc,
        type_list<Ts...> list,
        Fn&& fn) {
        register_typed(
            name,
            suite_name,
            list,
            std::forward<Fn>(fn),
            std::move(opts),
            loc);
    }
};

} // namespace mtest::detail

export namespace mtest {

template <typename Fn>
    requires std::invocable<std::remove_cvref_t<Fn>&>
void test(
    string_view name,
    Fn&& fn,
    test_options opts = {},
    source_location loc = source_location::current()) {
    detail::registry::instance().add_test(
        std::string{name},
        {},
        std::move(opts),
        loc,
        detail::unique_task{std::forward<Fn>(fn)});
}

template <typename Fn>
    requires (std::is_empty_v<std::remove_cvref_t<Fn>> &&
              std::is_default_constructible_v<std::remove_cvref_t<Fn>> &&
              requires { std::remove_cvref_t<Fn>{}(); })
void constexpr_test(
    string_view name,
    Fn&&,
    test_options opts = {},
    source_location loc = source_location::current()) {
    using F = std::remove_cvref_t<Fn>;
    (void)detail::verify_consteval<F>();
    opts.is_constexpr = true;
    detail::registry::instance().add_test(
        std::string{name},
        {},
        std::move(opts),
        loc,
        detail::unique_task{[] { F{}(); }});
}

template <auto Fn>
void constexpr_test(
    string_view name,
    test_options opts = {},
    source_location loc = source_location::current()) {
    (void)detail::verify_consteval_nttp<Fn>();
    opts.is_constexpr = true;
    detail::registry::instance().add_test(
        std::string{name},
        {},
        std::move(opts),
        loc,
        detail::unique_task{[] { Fn(); }});
}

template <typename Params, typename Fn>
void parameterized(
    string_view name,
    Params&& params,
    Fn&& fn,
    test_options opts = {},
    source_location loc = source_location::current()) {
    detail::register_parameterized(
        name,
        {},
        std::forward<Params>(params),
        std::forward<Fn>(fn),
        std::move(opts),
        loc);
}

template <typename... Ts, typename Fn>
void typed(
    string_view name,
    Fn&& fn,
    test_options opts = {},
    source_location loc = source_location::current()) {
    detail::register_typed(
        name,
        {},
        type_list<Ts...>{},
        std::forward<Fn>(fn),
        std::move(opts),
        loc);
}

template <typename... Ts, typename Fn>
void typed(
    string_view name,
    type_list<Ts...> list,
    Fn&& fn,
    test_options opts = {},
    source_location loc = source_location::current()) {
    detail::register_typed(
        name,
        {},
        list,
        std::forward<Fn>(fn),
        std::move(opts),
        loc);
}

class suite_builder {
public:
    explicit suite_builder(std::size_t suite_idx) noexcept : suite_idx_(suite_idx) {}

    template <typename Fn>
        requires std::invocable<std::remove_cvref_t<Fn>&>
    void test(
        string_view name,
        Fn&& fn,
        test_options opts = {},
        source_location loc = source_location::current()) {
        detail::registry::instance().add_test(
            std::string{name},
            {},
            std::move(opts),
            loc,
            detail::unique_task{std::forward<Fn>(fn)},
            suite_idx_);
    }

    template <typename Fn>
        requires (std::is_empty_v<std::remove_cvref_t<Fn>> &&
                  std::is_default_constructible_v<std::remove_cvref_t<Fn>> &&
                  requires { std::remove_cvref_t<Fn>{}(); })
    void constexpr_test(
        string_view name,
        Fn&&,
        test_options opts = {},
        source_location loc = source_location::current()) {
        using F = std::remove_cvref_t<Fn>;
        (void)detail::verify_consteval<F>();
        opts.is_constexpr = true;
        detail::registry::instance().add_test(
            std::string{name},
            {},
            std::move(opts),
            loc,
            detail::unique_task{[] { F{}(); }},
            suite_idx_);
    }

    template <auto Fn>
    void constexpr_test(
        string_view name,
        test_options opts = {},
        source_location loc = source_location::current()) {
        (void)detail::verify_consteval_nttp<Fn>();
        opts.is_constexpr = true;
        detail::registry::instance().add_test(
            std::string{name},
            {},
            std::move(opts),
            loc,
            detail::unique_task{[] { Fn(); }},
            suite_idx_);
    }

    template <typename Params, typename Fn>
    void parameterized(
        string_view name,
        Params&& params,
        Fn&& fn,
        test_options opts = {},
        source_location loc = source_location::current()) {
        detail::register_parameterized(
            name,
            {},
            std::forward<Params>(params),
            std::forward<Fn>(fn),
            std::move(opts),
            loc,
            suite_idx_);
    }

    template <typename... Ts, typename Fn>
    void typed(
        string_view name,
        Fn&& fn,
        test_options opts = {},
        source_location loc = source_location::current()) {
        detail::register_typed(
            name,
            {},
            type_list<Ts...>{},
            std::forward<Fn>(fn),
            std::move(opts),
            loc,
            suite_idx_);
    }

    template <typename Fn>
        requires std::invocable<std::remove_cvref_t<Fn>&>
    void before_all(Fn&& fn) {
        detail::registry::instance().get_suite(suite_idx_).before_all.emplace_back(std::forward<Fn>(fn));
    }

    template <typename Fn>
        requires std::invocable<std::remove_cvref_t<Fn>&>
    void after_all(Fn&& fn) {
        detail::registry::instance().get_suite(suite_idx_).after_all.emplace_back(std::forward<Fn>(fn));
    }

    template <typename Fn>
        requires std::invocable<std::remove_cvref_t<Fn>&>
    void before_each(Fn&& fn) {
        detail::registry::instance().get_suite(suite_idx_).before_each.emplace_back(std::forward<Fn>(fn));
    }

    template <typename Fn>
        requires std::invocable<std::remove_cvref_t<Fn>&>
    void after_each(Fn&& fn) {
        detail::registry::instance().get_suite(suite_idx_).after_each.emplace_back(std::forward<Fn>(fn));
    }

    std::size_t suite_index() const noexcept {
        return suite_idx_;
    }

private:
    std::size_t suite_idx_;
};

class suite {
public:
    template <typename SetupFn>
        requires std::invocable<SetupFn&, suite_builder&>
    suite(
        string_view name,
        SetupFn&& setup,
        suite_options opts = {},
        source_location = source_location::current()) {
        const std::size_t idx = detail::registry::instance().add_suite(std::string{name}, std::move(opts));
        suite_builder builder{idx};
        setup(builder);
    }
};

} // namespace mtest
