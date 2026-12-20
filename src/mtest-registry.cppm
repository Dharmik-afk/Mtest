export module mtest:registry;

import std;
import :types;
import :format;
import :assertions;

export namespace mtest::detail {

inline constexpr SizeT no_suite = static_cast<SizeT>(-1);

struct Registration {};

enum class HookKind {
    before_all,
    after_all,
    before_each,
    after_each,
};

} // namespace mtest::detail

export namespace mtest::detail::suite_fallback {

consteval StringView mtest_active_suite() noexcept {
    return {};
}

inline SizeT mtest_active_suite_id() noexcept {
    return no_suite;
}

} // namespace mtest::detail::suite_fallback

export namespace mtest {

template <typename... Ts>
struct TypeList {};

template <typename... Ts>
using type_list [[deprecated("use mtest::TypeList instead")]] = TypeList<Ts...>;

class SuiteBuilder;

} // namespace mtest

namespace mtest::detail {

template <typename T>
concept TupleLikeNonRange =
    (!std::ranges::input_range<const T&>) &&
    requires { std::tuple_size<std::remove_cvref_t<T>>::value; };

template <typename P>
concept ParamCollection =
    std::ranges::input_range<const std::remove_cvref_t<P>&> ||
    TupleLikeNonRange<std::remove_cvref_t<P>>;

template <typename... Ts>
struct UnwrapTypeList {
    using type = TypeList<Ts...>;
};

template <typename... Ts>
struct UnwrapTypeList<TypeList<Ts...>> {
    using type = TypeList<Ts...>;
};

template <typename... Ts>
using UnwrapTypeListT = typename UnwrapTypeList<Ts...>::type;

template <typename Sig>
struct UnaryRefTraits {
    using arg_type = void;
    static constexpr bool valid = false;
};

template <typename R, typename C, typename Arg>
struct UnaryRefTraits<R (C::*)(Arg&)> {
    using arg_type = std::remove_const_t<Arg>;
    static constexpr bool valid = true;
};

template <typename R, typename C, typename Arg>
struct UnaryRefTraits<R (C::*)(Arg&) const> {
    using arg_type = std::remove_const_t<Arg>;
    static constexpr bool valid = true;
};

template <typename R, typename C, typename Arg>
struct UnaryRefTraits<R (C::*)(Arg&) noexcept> {
    using arg_type = std::remove_const_t<Arg>;
    static constexpr bool valid = true;
};

template <typename R, typename C, typename Arg>
struct UnaryRefTraits<R (C::*)(Arg&) const noexcept> {
    using arg_type = std::remove_const_t<Arg>;
    static constexpr bool valid = true;
};

template <typename R, typename Arg>
struct UnaryRefTraits<R (*)(Arg&)> {
    using arg_type = std::remove_const_t<Arg>;
    static constexpr bool valid = true;
};

template <typename R, typename Arg>
struct UnaryRefTraits<R (*)(Arg&) noexcept> {
    using arg_type = std::remove_const_t<Arg>;
    static constexpr bool valid = true;
};

template <typename Fn>
struct FixtureTraits {
    using type = void;
    static constexpr bool valid = false;
};

template <typename Fn>
    requires std::is_pointer_v<std::decay_t<Fn>>
struct FixtureTraits<Fn> {
    using traits = UnaryRefTraits<std::decay_t<Fn>>;
    using type = typename traits::arg_type;
    static constexpr bool valid = traits::valid;
};

template <typename Fn>
    requires (!std::is_pointer_v<std::decay_t<Fn>> && requires { &std::remove_cvref_t<Fn>::operator(); })
struct FixtureTraits<Fn> {
    using traits = UnaryRefTraits<decltype(&std::remove_cvref_t<Fn>::operator())>;
    using type = typename traits::arg_type;
    static constexpr bool valid = traits::valid;
};

template <typename Fn>
concept DeducedFixtureCallable =
    (!std::invocable<std::remove_cvref_t<Fn>&>) &&
    FixtureTraits<Fn>::valid &&
    (!std::same_as<typename FixtureTraits<Fn>::type, SuiteBuilder>) &&
    std::default_initializable<typename FixtureTraits<Fn>::type>;

template <typename Fn>
concept ZeroArgCallable = std::invocable<std::remove_cvref_t<Fn>&>;

template <typename Fn>
concept TestCallable = ZeroArgCallable<Fn> || DeducedFixtureCallable<Fn>;

template <typename Fn>
concept ConstexprCallable =
    std::is_empty_v<std::remove_cvref_t<Fn>> &&
    std::is_default_constructible_v<std::remove_cvref_t<Fn>> &&
    requires { std::remove_cvref_t<Fn>{}(); };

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

inline void append_unique_tags(std::vector<std::string>& dst, const std::vector<std::string>& src) {
    for (const auto& t : src) {
        if (std::ranges::find(dst, t) == dst.end()) {
            dst.push_back(t);
        }
    }
}

} // namespace mtest::detail

export namespace mtest::detail {

class UniqueTask {
public:
    UniqueTask() = default;

    template <typename Fn>
        requires (!std::same_as<std::remove_cvref_t<Fn>, UniqueTask> && std::invocable<std::remove_cvref_t<Fn>&>)
    UniqueTask(Fn&& fn)
        : impl_(std::make_unique<Model<std::remove_cvref_t<Fn>>>(std::forward<Fn>(fn))) {}

    void operator()() const {
        if (impl_) {
            impl_->invoke();
        }
    }

    explicit operator bool() const noexcept {
        return impl_ != nullptr;
    }

private:
    struct ConceptT {
        virtual ~ConceptT() = default;
        virtual void invoke() = 0;
    };

    template <typename Fn>
    struct Model final : ConceptT {
        explicit Model(Fn&& fn) : fn_(std::move(fn)) {}
        explicit Model(const Fn& fn) : fn_(fn) {}
        void invoke() override {
            fn_();
        }
        Fn fn_;
    };

    std::unique_ptr<ConceptT> impl_;
};

struct SuiteRecord {
    std::string name;
    SuiteOptions options;
    std::optional<std::size_t> parent_index;
    std::vector<UniqueTask> before_all;
    std::vector<UniqueTask> after_all;
    std::vector<UniqueTask> before_each;
    std::vector<UniqueTask> after_each;
};

struct TestEntry {
    TestMetadata metadata;
    UniqueTask fn;
    std::optional<std::size_t> suite_index;
};

class Registry {
public:
    static Registry& instance() {
        static Registry inst;
        return inst;
    }

    std::size_t add_suite(
        std::string name,
        SuiteOptions opts,
        std::optional<std::size_t> parent_idx = std::nullopt) {
        if (parent_idx.has_value()) {
            const auto& parent = suites_.at(*parent_idx);
            if (!parent.name.empty() && !name.empty()) {
                name = parent.name + "::" + name;
            } else if (!parent.name.empty()) {
                name = parent.name;
            }
            append_unique_tags(opts.tags, parent.options.tags);
            if (parent.options.skip && !opts.skip) {
                opts.skip = true;
                opts.skip_reason = parent.options.skip_reason;
            }
        }
        suites_.push_back(SuiteRecord{
            .name = std::move(name),
            .options = std::move(opts),
            .parent_index = parent_idx,
        });
        return suites_.size() - 1;
    }

    SuiteRecord& get_suite(std::size_t idx) {
        return suites_.at(idx);
    }

    const SuiteRecord& get_suite(std::size_t idx) const {
        return suites_.at(idx);
    }

    void push_suite(std::size_t idx) {
        active_suite_stack_.push_back(idx);
    }

    void pop_suite() noexcept {
        if (!active_suite_stack_.empty()) {
            active_suite_stack_.pop_back();
        }
    }

    std::optional<std::size_t> current_suite() const noexcept {
        if (active_suite_stack_.empty()) {
            return std::nullopt;
        }
        return active_suite_stack_.back();
    }

    void add_test(
        std::string name,
        std::string suite_name,
        TestOptions opts,
        SourceLocation loc,
        UniqueTask fn,
        std::optional<std::size_t> suite_idx = std::nullopt) {
        if (suite_idx.has_value()) {
            const auto& sr = suites_.at(*suite_idx);
            if (suite_name.empty()) {
                suite_name = sr.name;
            }
            append_unique_tags(opts.tags, sr.options.tags);
            if (sr.options.skip && !opts.skip) {
                opts.skip = true;
                opts.skip_reason = sr.options.skip_reason;
            }
        }

        std::string base_id = suite_name.empty() ? name : (suite_name + "::" + name);
        auto& count = id_counts_[base_id];
        ++count;
        std::string unique_id = count == 1 ? base_id : (base_id + " #" + std::to_string(count));

        tests_.push_back(TestEntry{
            .metadata = TestMetadata{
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

    std::span<const TestEntry> tests() const noexcept {
        return tests_;
    }

    std::span<const SuiteRecord> suites() const noexcept {
        return suites_;
    }

private:
    Registry() = default;

    std::vector<SuiteRecord> suites_;
    std::vector<TestEntry> tests_;
    std::vector<std::size_t> active_suite_stack_;
    std::unordered_map<std::string, std::size_t> id_counts_;
};

class SuiteScope {
public:
    explicit SuiteScope(std::size_t idx) {
        Registry::instance().push_suite(idx);
    }
    ~SuiteScope() {
        Registry::instance().pop_suite();
    }
    SuiteScope(const SuiteScope&) = delete;
    SuiteScope& operator=(const SuiteScope&) = delete;
};

inline void add_suite_hook(std::size_t suite_idx, HookKind kind, UniqueTask fn) {
    auto& sr = Registry::instance().get_suite(suite_idx);
    switch (kind) {
    case HookKind::before_all: sr.before_all.push_back(std::move(fn)); break;
    case HookKind::after_all: sr.after_all.push_back(std::move(fn)); break;
    case HookKind::before_each: sr.before_each.push_back(std::move(fn)); break;
    case HookKind::after_each: sr.after_each.push_back(std::move(fn)); break;
    }
}

struct HookRegistrar {
    template <typename Fn>
    HookRegistrar(HookKind kind, SizeT suite_id, Fn&& fn) {
        if (suite_id == no_suite) {
            throw std::logic_error("mtest suite hook macro used outside SUITE_BEGIN ... SUITE_END");
        }
        add_suite_hook(suite_id, kind, UniqueTask{std::forward<Fn>(fn)});
    }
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

inline TestOptions make_test_options() {
    return {};
}

inline TestOptions make_test_options(StringView tag_spec) {
    TestOptions opts;
    opts.tags = parse_tag_spec(tag_spec);
    return opts;
}

inline TestOptions make_test_options(TestOptions opts) {
    return opts;
}

inline SuiteOptions make_suite_options() {
    return {};
}

inline SuiteOptions make_suite_options(StringView tag_spec) {
    SuiteOptions opts;
    opts.tags = parse_tag_spec(tag_spec);
    return opts;
}

inline SuiteOptions make_suite_options(SuiteOptions opts) {
    return opts;
}

inline SizeT register_lexical_suite(StringView name, SuiteOptions opts, SizeT parent_id) {
    const std::optional<std::size_t> parent = (parent_id == no_suite)
        ? std::nullopt
        : std::optional<std::size_t>{parent_id};
    return Registry::instance().add_suite(std::string{name}, std::move(opts), parent);
}

inline std::optional<std::size_t> to_opt_suite(SizeT suite_id) noexcept {
    if (suite_id != no_suite) {
        return suite_id;
    }
    return Registry::instance().current_suite();
}

template <typename Arg>
decltype(auto) make_params(Arg&& arg) {
    using U = std::remove_cvref_t<Arg>;
    if constexpr (std::ranges::input_range<const U&> || TupleLikeNonRange<U>) {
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

template <typename Fn>
UniqueTask make_test_task(Fn&& fn) {
    using F = std::remove_cvref_t<Fn>;
    if constexpr (ZeroArgCallable<F>) {
        return UniqueTask{std::forward<Fn>(fn)};
    } else {
        using Fixture = typename FixtureTraits<F>::type;
        return UniqueTask{[fn = std::forward<Fn>(fn)]() mutable {
            Fixture fixture{};
            fn(fixture);
        }};
    }
}

template <typename Fixture, typename Fn>
UniqueTask make_fixture_task(Fn&& fn) {
    using F = std::remove_cvref_t<Fn>;
    return UniqueTask{[fn = std::forward<Fn>(fn)]() mutable {
        Fixture fixture{};
        if constexpr (std::invocable<F&, Fixture&>) {
            fn(fixture);
        } else {
            fn();
        }
    }};
}

template <typename Params, typename Fn>
void register_parameterized(
    std::string_view base_name,
    std::string_view suite_name,
    Params&& params,
    Fn&& fn,
    TestOptions opts,
    SourceLocation loc,
    std::optional<std::size_t> suite_idx = std::nullopt) {
    using P = std::remove_cvref_t<Params>;
    using F = std::remove_cvref_t<Fn>;
    auto shared_fn = std::make_shared<F>(std::forward<Fn>(fn));

    if constexpr (std::ranges::input_range<const P&>) {
        std::size_t idx = 0;
        for (const auto& elem : params) {
            using E = std::remove_cvref_t<decltype(elem)>;
            std::string case_name = std::string{base_name} + " [" + std::to_string(idx) + ": " + stringify(elem) + "]";
            Registry::instance().add_test(
                std::move(case_name),
                std::string{suite_name},
                opts,
                loc,
                UniqueTask{[shared_fn, val = E(elem)]() { invoke_param_fn(*shared_fn, val); }},
                suite_idx);
            ++idx;
        }
    } else if constexpr (TupleLikeNonRange<P>) {
        constexpr std::size_t N = std::tuple_size_v<P>;
        [&]<std::size_t... Is>(std::index_sequence<Is...>) {
            (([&] {
                const auto& elem = std::get<Is>(params);
                using E = std::remove_cvref_t<decltype(elem)>;
                std::string case_name = std::string{base_name} + " [" + std::to_string(Is) + ": " + stringify(elem) + "]";
                Registry::instance().add_test(
                    std::move(case_name),
                    std::string{suite_name},
                    opts,
                    loc,
                    UniqueTask{[shared_fn, val = E(elem)]() { invoke_param_fn(*shared_fn, val); }},
                    suite_idx);
            }()), ...);
        }(std::make_index_sequence<N>{});
    }
}

template <typename... Ts, typename Fn>
void register_typed_impl(
    std::string_view base_name,
    std::string_view suite_name,
    TypeList<Ts...>,
    Fn&& fn,
    TestOptions opts,
    SourceLocation loc,
    std::optional<std::size_t> suite_idx = std::nullopt) {
    using F = std::remove_cvref_t<Fn>;
    auto shared_fn = std::make_shared<F>(std::forward<Fn>(fn));
    (([&] {
        std::string case_name = std::string{base_name} + " <" + std::string{type_name<Ts>()} + ">";
        Registry::instance().add_test(
            std::move(case_name),
            std::string{suite_name},
            opts,
            loc,
            UniqueTask{[shared_fn]() { shared_fn->template operator()<Ts>(); }},
            suite_idx);
    }()), ...);
}

template <typename... Ts, typename Fn>
void register_typed(
    std::string_view base_name,
    std::string_view suite_name,
    TypeList<Ts...>,
    Fn&& fn,
    TestOptions opts,
    SourceLocation loc,
    std::optional<std::size_t> suite_idx = std::nullopt) {
    register_typed_impl(
        base_name,
        suite_name,
        UnwrapTypeListT<Ts...>{},
        std::forward<Fn>(fn),
        std::move(opts),
        loc,
        suite_idx);
}

struct ConstexprTestTag {};
struct ParameterizedTestTag {};
struct TypedTestTag {};

struct AutoRegistrar {
    template <typename Fn>
    AutoRegistrar(
        StringView name,
        SizeT suite_id,
        TestOptions opts,
        SourceLocation loc,
        Fn&& fn) {
        Registry::instance().add_test(
            std::string{name},
            {},
            std::move(opts),
            loc,
            UniqueTask{std::forward<Fn>(fn)},
            to_opt_suite(suite_id));
    }

    template <typename Fn>
        requires ConstexprCallable<Fn>
    AutoRegistrar(
        ConstexprTestTag,
        StringView name,
        SizeT suite_id,
        SourceLocation loc,
        Fn&&) {
        register_cx<Fn>(name, suite_id, {}, loc);
    }

    template <typename Fn>
        requires ConstexprCallable<Fn>
    AutoRegistrar(
        ConstexprTestTag,
        StringView name,
        SizeT suite_id,
        SourceLocation loc,
        StringView tags,
        Fn&&) {
        register_cx<Fn>(name, suite_id, make_test_options(tags), loc);
    }

    template <typename Fn>
        requires ConstexprCallable<Fn>
    AutoRegistrar(
        ConstexprTestTag,
        StringView name,
        SizeT suite_id,
        SourceLocation loc,
        TestOptions opts,
        Fn&&) {
        register_cx<Fn>(name, suite_id, std::move(opts), loc);
    }

    template <typename Params, typename Fn>
    AutoRegistrar(
        ParameterizedTestTag,
        StringView name,
        SizeT suite_id,
        TestOptions opts,
        SourceLocation loc,
        Params&& params,
        Fn&& fn) {
        register_parameterized(
            name,
            {},
            std::forward<Params>(params),
            std::forward<Fn>(fn),
            std::move(opts),
            loc,
            to_opt_suite(suite_id));
    }

    template <typename... Ts, typename Fn>
    AutoRegistrar(
        TypedTestTag,
        StringView name,
        SizeT suite_id,
        TestOptions opts,
        SourceLocation loc,
        TypeList<Ts...> list,
        Fn&& fn) {
        register_typed(
            name,
            {},
            list,
            std::forward<Fn>(fn),
            std::move(opts),
            loc,
            to_opt_suite(suite_id));
    }

private:
    template <typename Fn>
    static void register_cx(StringView name, SizeT suite_id, TestOptions opts, SourceLocation loc) {
        using F = std::remove_cvref_t<Fn>;
        (void)verify_consteval<F>();
        opts.is_constexpr = true;
        Registry::instance().add_test(
            std::string{name},
            {},
            std::move(opts),
            loc,
            UniqueTask{[] { F{}(); }},
            to_opt_suite(suite_id));
    }
};

inline void register_active_hook(HookKind kind, UniqueTask fn) {
    const auto sidx = Registry::instance().current_suite();
    if (!sidx.has_value()) {
        throw std::logic_error("mtest suite hook must be registered inside mtest::Suite or mtest::Tests");
    }
    add_suite_hook(*sidx, kind, std::move(fn));
}

} // namespace mtest::detail

export namespace mtest {

template <typename Fn>
    requires detail::TestCallable<Fn>
detail::Registration test(
    StringView name,
    Fn&& fn,
    SourceLocation loc = SourceLocation::current()) {
    detail::Registry::instance().add_test(
        std::string{name},
        {},
        {},
        loc,
        detail::make_test_task(std::forward<Fn>(fn)),
        detail::Registry::instance().current_suite());
    return {};
}

template <typename Fn>
    requires detail::TestCallable<Fn>
detail::Registration test(
    StringView name,
    StringView tags,
    Fn&& fn,
    SourceLocation loc = SourceLocation::current()) {
    detail::Registry::instance().add_test(
        std::string{name},
        {},
        detail::make_test_options(tags),
        loc,
        detail::make_test_task(std::forward<Fn>(fn)),
        detail::Registry::instance().current_suite());
    return {};
}

template <typename Fn>
    requires detail::TestCallable<Fn>
detail::Registration test(
    StringView name,
    TestOptions opts,
    Fn&& fn,
    SourceLocation loc = SourceLocation::current()) {
    detail::Registry::instance().add_test(
        std::string{name},
        {},
        std::move(opts),
        loc,
        detail::make_test_task(std::forward<Fn>(fn)),
        detail::Registry::instance().current_suite());
    return {};
}

template <typename Fn>
    requires detail::TestCallable<Fn>
[[deprecated("pass tags or TestOptions before the callable: test(name, \"[tag]\", fn)")]]
detail::Registration test(
    StringView name,
    Fn&& fn,
    TestOptions opts,
    SourceLocation loc = SourceLocation::current()) {
    detail::Registry::instance().add_test(
        std::string{name},
        {},
        std::move(opts),
        loc,
        detail::make_test_task(std::forward<Fn>(fn)),
        detail::Registry::instance().current_suite());
    return {};
}

template <typename Fixture, typename Fn>
    requires (std::default_initializable<Fixture> &&
              (std::invocable<std::remove_cvref_t<Fn>&, Fixture&> ||
               std::invocable<std::remove_cvref_t<Fn>&>))
detail::Registration test(
    StringView name,
    Fn&& fn,
    SourceLocation loc = SourceLocation::current()) {
    detail::Registry::instance().add_test(
        std::string{name},
        {},
        {},
        loc,
        detail::make_fixture_task<Fixture>(std::forward<Fn>(fn)),
        detail::Registry::instance().current_suite());
    return {};
}

template <typename Fixture, typename Fn>
    requires (std::default_initializable<Fixture> &&
              (std::invocable<std::remove_cvref_t<Fn>&, Fixture&> ||
               std::invocable<std::remove_cvref_t<Fn>&>))
detail::Registration test(
    StringView name,
    StringView tags,
    Fn&& fn,
    SourceLocation loc = SourceLocation::current()) {
    detail::Registry::instance().add_test(
        std::string{name},
        {},
        detail::make_test_options(tags),
        loc,
        detail::make_fixture_task<Fixture>(std::forward<Fn>(fn)),
        detail::Registry::instance().current_suite());
    return {};
}

template <typename Fixture, typename Fn>
    requires (std::default_initializable<Fixture> &&
              (std::invocable<std::remove_cvref_t<Fn>&, Fixture&> ||
               std::invocable<std::remove_cvref_t<Fn>&>))
detail::Registration test(
    StringView name,
    TestOptions opts,
    Fn&& fn,
    SourceLocation loc = SourceLocation::current()) {
    detail::Registry::instance().add_test(
        std::string{name},
        {},
        std::move(opts),
        loc,
        detail::make_fixture_task<Fixture>(std::forward<Fn>(fn)),
        detail::Registry::instance().current_suite());
    return {};
}

template <typename Fn>
    requires detail::ConstexprCallable<Fn>
detail::Registration constexpr_test(
    StringView name,
    Fn&&,
    SourceLocation loc = SourceLocation::current()) {
    using F = std::remove_cvref_t<Fn>;
    (void)detail::verify_consteval<F>();
    TestOptions opts;
    opts.is_constexpr = true;
    detail::Registry::instance().add_test(
        std::string{name},
        {},
        std::move(opts),
        loc,
        detail::UniqueTask{[] { F{}(); }},
        detail::Registry::instance().current_suite());
    return {};
}

template <typename Fn>
    requires detail::ConstexprCallable<Fn>
detail::Registration constexpr_test(
    StringView name,
    StringView tags,
    Fn&&,
    SourceLocation loc = SourceLocation::current()) {
    using F = std::remove_cvref_t<Fn>;
    (void)detail::verify_consteval<F>();
    auto opts = detail::make_test_options(tags);
    opts.is_constexpr = true;
    detail::Registry::instance().add_test(
        std::string{name},
        {},
        std::move(opts),
        loc,
        detail::UniqueTask{[] { F{}(); }},
        detail::Registry::instance().current_suite());
    return {};
}

template <typename Fn>
    requires detail::ConstexprCallable<Fn>
detail::Registration constexpr_test(
    StringView name,
    TestOptions opts,
    Fn&&,
    SourceLocation loc = SourceLocation::current()) {
    using F = std::remove_cvref_t<Fn>;
    (void)detail::verify_consteval<F>();
    opts.is_constexpr = true;
    detail::Registry::instance().add_test(
        std::string{name},
        {},
        std::move(opts),
        loc,
        detail::UniqueTask{[] { F{}(); }},
        detail::Registry::instance().current_suite());
    return {};
}

template <typename Fn>
    requires detail::ConstexprCallable<Fn>
[[deprecated("pass tags or TestOptions before the callable: constexpr_test(name, \"[tag]\", fn)")]]
detail::Registration constexpr_test(
    StringView name,
    Fn&&,
    TestOptions opts,
    SourceLocation loc = SourceLocation::current()) {
    using F = std::remove_cvref_t<Fn>;
    (void)detail::verify_consteval<F>();
    opts.is_constexpr = true;
    detail::Registry::instance().add_test(
        std::string{name},
        {},
        std::move(opts),
        loc,
        detail::UniqueTask{[] { F{}(); }},
        detail::Registry::instance().current_suite());
    return {};
}

template <auto Fn>
[[deprecated("use constexpr_test(name, lambda) instead")]]
detail::Registration constexpr_test(
    StringView name,
    TestOptions opts = {},
    SourceLocation loc = SourceLocation::current()) {
    (void)detail::verify_consteval_nttp<Fn>();
    opts.is_constexpr = true;
    detail::Registry::instance().add_test(
        std::string{name},
        {},
        std::move(opts),
        loc,
        detail::UniqueTask{[] { Fn(); }},
        detail::Registry::instance().current_suite());
    return {};
}

template <typename Params, typename Fn>
    requires detail::ParamCollection<Params>
detail::Registration parameterized(
    StringView name,
    Params&& params,
    Fn&& fn,
    SourceLocation loc = SourceLocation::current()) {
    detail::register_parameterized(
        name,
        {},
        std::forward<Params>(params),
        std::forward<Fn>(fn),
        {},
        loc,
        detail::Registry::instance().current_suite());
    return {};
}

template <typename Params, typename Fn>
    requires detail::ParamCollection<Params>
detail::Registration parameterized(
    StringView name,
    StringView tags,
    Params&& params,
    Fn&& fn,
    SourceLocation loc = SourceLocation::current()) {
    detail::register_parameterized(
        name,
        {},
        std::forward<Params>(params),
        std::forward<Fn>(fn),
        detail::make_test_options(tags),
        loc,
        detail::Registry::instance().current_suite());
    return {};
}

template <typename Params, typename Fn>
    requires detail::ParamCollection<Params>
detail::Registration parameterized(
    StringView name,
    TestOptions opts,
    Params&& params,
    Fn&& fn,
    SourceLocation loc = SourceLocation::current()) {
    detail::register_parameterized(
        name,
        {},
        std::forward<Params>(params),
        std::forward<Fn>(fn),
        std::move(opts),
        loc,
        detail::Registry::instance().current_suite());
    return {};
}

template <typename Params, typename Fn>
    requires detail::ParamCollection<Params>
[[deprecated("pass tags or TestOptions before params: parameterized(name, \"[tag]\", params, fn)")]]
detail::Registration parameterized(
    StringView name,
    Params&& params,
    Fn&& fn,
    TestOptions opts,
    SourceLocation loc = SourceLocation::current()) {
    detail::register_parameterized(
        name,
        {},
        std::forward<Params>(params),
        std::forward<Fn>(fn),
        std::move(opts),
        loc,
        detail::Registry::instance().current_suite());
    return {};
}

template <typename T, typename Fn>
detail::Registration parameterized(
    StringView name,
    std::initializer_list<T> params,
    Fn&& fn,
    SourceLocation loc = SourceLocation::current()) {
    detail::register_parameterized(
        name,
        {},
        std::vector<T>(params),
        std::forward<Fn>(fn),
        {},
        loc,
        detail::Registry::instance().current_suite());
    return {};
}

template <typename T, typename Fn>
detail::Registration parameterized(
    StringView name,
    StringView tags,
    std::initializer_list<T> params,
    Fn&& fn,
    SourceLocation loc = SourceLocation::current()) {
    detail::register_parameterized(
        name,
        {},
        std::vector<T>(params),
        std::forward<Fn>(fn),
        detail::make_test_options(tags),
        loc,
        detail::Registry::instance().current_suite());
    return {};
}

template <typename T, typename Fn>
detail::Registration parameterized(
    StringView name,
    TestOptions opts,
    std::initializer_list<T> params,
    Fn&& fn,
    SourceLocation loc = SourceLocation::current()) {
    detail::register_parameterized(
        name,
        {},
        std::vector<T>(params),
        std::forward<Fn>(fn),
        std::move(opts),
        loc,
        detail::Registry::instance().current_suite());
    return {};
}

template <typename... Ts, typename Fn>
    requires (sizeof...(Ts) > 0)
detail::Registration typed(
    StringView name,
    Fn&& fn,
    SourceLocation loc = SourceLocation::current()) {
    detail::register_typed(
        name,
        {},
        TypeList<Ts...>{},
        std::forward<Fn>(fn),
        {},
        loc,
        detail::Registry::instance().current_suite());
    return {};
}

template <typename... Ts, typename Fn>
    requires (sizeof...(Ts) > 0)
detail::Registration typed(
    StringView name,
    StringView tags,
    Fn&& fn,
    SourceLocation loc = SourceLocation::current()) {
    detail::register_typed(
        name,
        {},
        TypeList<Ts...>{},
        std::forward<Fn>(fn),
        detail::make_test_options(tags),
        loc,
        detail::Registry::instance().current_suite());
    return {};
}

template <typename... Ts, typename Fn>
    requires (sizeof...(Ts) > 0)
detail::Registration typed(
    StringView name,
    TestOptions opts,
    Fn&& fn,
    SourceLocation loc = SourceLocation::current()) {
    detail::register_typed(
        name,
        {},
        TypeList<Ts...>{},
        std::forward<Fn>(fn),
        std::move(opts),
        loc,
        detail::Registry::instance().current_suite());
    return {};
}

template <typename... Ts, typename Fn>
    requires (sizeof...(Ts) > 0)
[[deprecated("pass tags or TestOptions before the callable: typed<Ts...>(name, \"[tag]\", fn)")]]
detail::Registration typed(
    StringView name,
    Fn&& fn,
    TestOptions opts,
    SourceLocation loc = SourceLocation::current()) {
    detail::register_typed(
        name,
        {},
        TypeList<Ts...>{},
        std::forward<Fn>(fn),
        std::move(opts),
        loc,
        detail::Registry::instance().current_suite());
    return {};
}

template <typename... Ts, typename Fn>
detail::Registration typed(
    StringView name,
    TypeList<Ts...> list,
    Fn&& fn,
    SourceLocation loc = SourceLocation::current()) {
    detail::register_typed(
        name,
        {},
        list,
        std::forward<Fn>(fn),
        {},
        loc,
        detail::Registry::instance().current_suite());
    return {};
}

template <typename... Ts, typename Fn>
detail::Registration typed(
    StringView name,
    StringView tags,
    TypeList<Ts...> list,
    Fn&& fn,
    SourceLocation loc = SourceLocation::current()) {
    detail::register_typed(
        name,
        {},
        list,
        std::forward<Fn>(fn),
        detail::make_test_options(tags),
        loc,
        detail::Registry::instance().current_suite());
    return {};
}

template <typename... Ts, typename Fn>
detail::Registration typed(
    StringView name,
    TestOptions opts,
    TypeList<Ts...> list,
    Fn&& fn,
    SourceLocation loc = SourceLocation::current()) {
    detail::register_typed(
        name,
        {},
        list,
        std::forward<Fn>(fn),
        std::move(opts),
        loc,
        detail::Registry::instance().current_suite());
    return {};
}

template <typename... Ts, typename Fn>
[[deprecated("pass tags or TestOptions before TypeList: typed(name, \"[tag]\", list, fn)")]]
detail::Registration typed(
    StringView name,
    TypeList<Ts...> list,
    Fn&& fn,
    TestOptions opts,
    SourceLocation loc = SourceLocation::current()) {
    detail::register_typed(
        name,
        {},
        list,
        std::forward<Fn>(fn),
        std::move(opts),
        loc,
        detail::Registry::instance().current_suite());
    return {};
}

template <typename Fn>
    requires detail::ZeroArgCallable<Fn>
void before_all(Fn&& fn) {
    detail::register_active_hook(detail::HookKind::before_all, detail::UniqueTask{std::forward<Fn>(fn)});
}

template <typename Fn>
    requires detail::ZeroArgCallable<Fn>
void after_all(Fn&& fn) {
    detail::register_active_hook(detail::HookKind::after_all, detail::UniqueTask{std::forward<Fn>(fn)});
}

template <typename Fn>
    requires detail::ZeroArgCallable<Fn>
void before_each(Fn&& fn) {
    detail::register_active_hook(detail::HookKind::before_each, detail::UniqueTask{std::forward<Fn>(fn)});
}

template <typename Fn>
    requires detail::ZeroArgCallable<Fn>
void after_each(Fn&& fn) {
    detail::register_active_hook(detail::HookKind::after_each, detail::UniqueTask{std::forward<Fn>(fn)});
}

class SuiteBuilder {
public:
    explicit SuiteBuilder(std::size_t suite_idx) noexcept : suite_idx_(suite_idx) {}

    template <typename Fn>
        requires detail::ZeroArgCallable<Fn>
    void test(
        StringView name,
        Fn&& fn,
        TestOptions opts = {},
        SourceLocation loc = SourceLocation::current()) {
        detail::Registry::instance().add_test(
            std::string{name},
            {},
            std::move(opts),
            loc,
            detail::UniqueTask{std::forward<Fn>(fn)},
            suite_idx_);
    }

    template <typename Fn>
        requires detail::ConstexprCallable<Fn>
    void constexpr_test(
        StringView name,
        Fn&&,
        TestOptions opts = {},
        SourceLocation loc = SourceLocation::current()) {
        using F = std::remove_cvref_t<Fn>;
        (void)detail::verify_consteval<F>();
        opts.is_constexpr = true;
        detail::Registry::instance().add_test(
            std::string{name},
            {},
            std::move(opts),
            loc,
            detail::UniqueTask{[] { F{}(); }},
            suite_idx_);
    }

    template <auto Fn>
    void constexpr_test(
        StringView name,
        TestOptions opts = {},
        SourceLocation loc = SourceLocation::current()) {
        (void)detail::verify_consteval_nttp<Fn>();
        opts.is_constexpr = true;
        detail::Registry::instance().add_test(
            std::string{name},
            {},
            std::move(opts),
            loc,
            detail::UniqueTask{[] { Fn(); }},
            suite_idx_);
    }

    template <typename Params, typename Fn>
    void parameterized(
        StringView name,
        Params&& params,
        Fn&& fn,
        TestOptions opts = {},
        SourceLocation loc = SourceLocation::current()) {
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
        StringView name,
        Fn&& fn,
        TestOptions opts = {},
        SourceLocation loc = SourceLocation::current()) {
        detail::register_typed(
            name,
            {},
            TypeList<Ts...>{},
            std::forward<Fn>(fn),
            std::move(opts),
            loc,
            suite_idx_);
    }

    template <typename Fn>
        requires detail::ZeroArgCallable<Fn>
    void before_all(Fn&& fn) {
        detail::add_suite_hook(suite_idx_, detail::HookKind::before_all, detail::UniqueTask{std::forward<Fn>(fn)});
    }

    template <typename Fn>
        requires detail::ZeroArgCallable<Fn>
    void after_all(Fn&& fn) {
        detail::add_suite_hook(suite_idx_, detail::HookKind::after_all, detail::UniqueTask{std::forward<Fn>(fn)});
    }

    template <typename Fn>
        requires detail::ZeroArgCallable<Fn>
    void before_each(Fn&& fn) {
        detail::add_suite_hook(suite_idx_, detail::HookKind::before_each, detail::UniqueTask{std::forward<Fn>(fn)});
    }

    template <typename Fn>
        requires detail::ZeroArgCallable<Fn>
    void after_each(Fn&& fn) {
        detail::add_suite_hook(suite_idx_, detail::HookKind::after_each, detail::UniqueTask{std::forward<Fn>(fn)});
    }

    std::size_t suite_index() const noexcept {
        return suite_idx_;
    }

private:
    std::size_t suite_idx_;
};

class Suite {
public:
    template <typename SetupFn>
        requires std::invocable<SetupFn&>
    Suite(
        StringView name,
        SetupFn&& setup,
        SourceLocation = SourceLocation::current()) {
        init_suite(name, {}, std::forward<SetupFn>(setup));
    }

    template <typename SetupFn>
        requires std::invocable<SetupFn&>
    Suite(
        StringView name,
        StringView tags,
        SetupFn&& setup,
        SourceLocation = SourceLocation::current()) {
        init_suite(name, detail::make_suite_options(tags), std::forward<SetupFn>(setup));
    }

    template <typename SetupFn>
        requires std::invocable<SetupFn&>
    Suite(
        StringView name,
        SuiteOptions opts,
        SetupFn&& setup,
        SourceLocation = SourceLocation::current()) {
        init_suite(name, std::move(opts), std::forward<SetupFn>(setup));
    }

    template <typename SetupFn>
        requires (!std::invocable<SetupFn&> && std::invocable<SetupFn&, SuiteBuilder&>)
    [[deprecated("pass a 0-argument callable [] { ... } to mtest::Suite and call mtest::test / mtest::before_each directly")]]
    Suite(
        StringView name,
        SetupFn&& setup,
        SuiteOptions opts = {},
        SourceLocation = SourceLocation::current()) {
        auto& reg = detail::Registry::instance();
        const std::size_t idx = reg.add_suite(std::string{name}, std::move(opts), reg.current_suite());
        detail::SuiteScope scope{idx};
        SuiteBuilder builder{idx};
        setup(builder);
    }

private:
    template <typename SetupFn>
    static void init_suite(StringView name, SuiteOptions opts, SetupFn&& setup) {
        auto& reg = detail::Registry::instance();
        const std::size_t idx = reg.add_suite(std::string{name}, std::move(opts), reg.current_suite());
        detail::SuiteScope scope{idx};
        setup();
    }
};

class Tests {
public:
    template <typename Fn>
        requires std::invocable<Fn&>
    Tests(Fn&& fn, SourceLocation = SourceLocation::current()) {
        init_tests({}, std::forward<Fn>(fn));
    }

    template <typename Fn>
        requires std::invocable<Fn&>
    Tests(StringView tags, Fn&& fn, SourceLocation = SourceLocation::current()) {
        init_tests(detail::make_suite_options(tags), std::forward<Fn>(fn));
    }

    template <typename Fn>
        requires std::invocable<Fn&>
    Tests(SuiteOptions opts, Fn&& fn, SourceLocation = SourceLocation::current()) {
        init_tests(std::move(opts), std::forward<Fn>(fn));
    }

private:
    template <typename Fn>
    static void init_tests(SuiteOptions opts, Fn&& fn) {
        auto& reg = detail::Registry::instance();
        const std::size_t idx = reg.add_suite({}, std::move(opts), reg.current_suite());
        detail::SuiteScope scope{idx};
        fn();
    }
};

using suite_builder [[deprecated("use mtest::SuiteBuilder instead")]] = SuiteBuilder;
using suite [[deprecated("use mtest::Suite instead")]] = Suite;
using tests [[deprecated("use mtest::Tests instead")]] = Tests;

} // namespace mtest
