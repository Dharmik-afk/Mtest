#pragma once
#ifndef MTEST_MACROS_HPP
#define MTEST_MACROS_HPP

// Pure preprocessor header: no #includes, no C++ declarations, no std:: spellings.
// All macros are CAPITAL_SNAKE_CASE.
// When included inside a C++23 module unit (.cppm), place in the Global Module Fragment (`module;`).
// Short unprefixed macros (TEST, EXPECT, REQUIRE, SECTION, SUITE_BEGIN, etc.) are enabled by default;
// define MTEST_NO_SHORT_MACROS before including this header to keep only MTEST_* macros.

#define MTEST_DETAIL_CAT_IMPL(a, b) a##b
#define MTEST_DETAIL_CAT(a, b) MTEST_DETAIL_CAT_IMPL(a, b)

#define MTEST_DETAIL_ACTIVE_SUITE() \
    ([]() consteval noexcept -> ::mtest::StringView { \
        using namespace ::mtest::detail::suite_fallback; \
        return mtest_active_suite(); \
    }())

#define MTEST_DETAIL_ACTIVE_SUITE_ID() \
    ([]() noexcept -> ::mtest::SizeT { \
        using namespace ::mtest::detail::suite_fallback; \
        return mtest_active_suite_id(); \
    }())

#define MTEST_SUITE_BEGIN(name, ...) \
    namespace MTEST_DETAIL_CAT(_mtest_suite_ns_, __COUNTER__) { \
    [[maybe_unused]] static const ::mtest::SizeT _mtest_lexical_suite_id = \
        ::mtest::detail::register_lexical_suite( \
            ::mtest::StringView{(name)}, \
            ::mtest::detail::make_suite_options(__VA_ARGS__), \
            MTEST_DETAIL_ACTIVE_SUITE_ID()); \
    inline ::mtest::SizeT mtest_active_suite_id() noexcept { \
        return _mtest_lexical_suite_id; \
    } \
    consteval ::mtest::StringView mtest_active_suite() noexcept { \
        return (name); \
    }

#define MTEST_SUITE_END() }

#define MTEST_DETAIL_HOOK_IMPL(id, kind) \
    static void MTEST_DETAIL_CAT(_mtest_hook_fn_, id)(); \
    [[maybe_unused]] static const ::mtest::detail::HookRegistrar MTEST_DETAIL_CAT(_mtest_hook_reg_, id){ \
        ::mtest::detail::HookKind::kind, \
        MTEST_DETAIL_ACTIVE_SUITE_ID(), \
        &MTEST_DETAIL_CAT(_mtest_hook_fn_, id) \
    }; \
    static void MTEST_DETAIL_CAT(_mtest_hook_fn_, id)()

#define MTEST_BEFORE_ALL() MTEST_DETAIL_HOOK_IMPL(__COUNTER__, before_all)
#define MTEST_AFTER_ALL() MTEST_DETAIL_HOOK_IMPL(__COUNTER__, after_all)
#define MTEST_BEFORE_EACH() MTEST_DETAIL_HOOK_IMPL(__COUNTER__, before_each)
#define MTEST_AFTER_EACH() MTEST_DETAIL_HOOK_IMPL(__COUNTER__, after_each)

#define MTEST_DETAIL_CASE_IMPL(id, name, ...) \
    static void MTEST_DETAIL_CAT(_mtest_case_fn_, id)(); \
    [[maybe_unused]] static const ::mtest::detail::AutoRegistrar MTEST_DETAIL_CAT(_mtest_case_reg_, id){ \
        ::mtest::StringView{(name)}, \
        MTEST_DETAIL_ACTIVE_SUITE_ID(), \
        ::mtest::detail::make_test_options(__VA_ARGS__), \
        ::mtest::SourceLocation::current(), \
        &MTEST_DETAIL_CAT(_mtest_case_fn_, id) \
    }; \
    static void MTEST_DETAIL_CAT(_mtest_case_fn_, id)()

#define MTEST_TEST(name, ...) \
    MTEST_DETAIL_CASE_IMPL(__COUNTER__, name __VA_OPT__(,) __VA_ARGS__)

#define MTEST_CASE(name, ...) \
    MTEST_TEST(name __VA_OPT__(,) __VA_ARGS__)

#define MTEST_DETAIL_FIXTURE_IMPL(id, fixture_type, name, ...) \
    struct MTEST_DETAIL_CAT(_mtest_fix_case_, id) : fixture_type { \
        void _mtest_run(); \
    }; \
    [[maybe_unused]] static const ::mtest::detail::AutoRegistrar MTEST_DETAIL_CAT(_mtest_fix_reg_, id){ \
        ::mtest::StringView{(name)}, \
        MTEST_DETAIL_ACTIVE_SUITE_ID(), \
        ::mtest::detail::make_test_options(__VA_ARGS__), \
        ::mtest::SourceLocation::current(), \
        []() { \
            MTEST_DETAIL_CAT(_mtest_fix_case_, id) _mtest_instance; \
            _mtest_instance._mtest_run(); \
        } \
    }; \
    inline void MTEST_DETAIL_CAT(_mtest_fix_case_, id)::_mtest_run()

#define MTEST_FIXTURE(fixture_type, name, ...) \
    MTEST_DETAIL_FIXTURE_IMPL(__COUNTER__, fixture_type, name __VA_OPT__(,) __VA_ARGS__)

#define MTEST_SECTION(name) \
    if (const ::mtest::detail::SectionGuard MTEST_DETAIL_CAT(_mtest_sec_, __COUNTER__){(name)})

#define MTEST_DETAIL_CONSTEXPR_TEST_IMPL(id, name, ...) \
    [[maybe_unused]] static const ::mtest::detail::AutoRegistrar MTEST_DETAIL_CAT(_mtest_cx_reg_, id)( \
        ::mtest::detail::ConstexprTestTag{}, \
        ::mtest::StringView{(name)}, \
        MTEST_DETAIL_ACTIVE_SUITE_ID(), \
        ::mtest::SourceLocation::current(), \
        __VA_ARGS__ \
    )

#define MTEST_CONSTEXPR_TEST(name, ...) \
    MTEST_DETAIL_CONSTEXPR_TEST_IMPL(__COUNTER__, name, __VA_ARGS__)

#define MTEST_DETAIL_PARAMETERIZED_IMPL(id, name, param_decl, ...) \
    struct MTEST_DETAIL_CAT(_mtest_param_fn_, id) { \
        void operator()(param_decl) const; \
    }; \
    [[maybe_unused]] static const ::mtest::detail::AutoRegistrar MTEST_DETAIL_CAT(_mtest_param_reg_, id){ \
        ::mtest::detail::ParameterizedTestTag{}, \
        ::mtest::StringView{(name)}, \
        MTEST_DETAIL_ACTIVE_SUITE_ID(), \
        ::mtest::detail::make_test_options(), \
        ::mtest::SourceLocation::current(), \
        ::mtest::detail::make_params(__VA_ARGS__), \
        MTEST_DETAIL_CAT(_mtest_param_fn_, id){} \
    }; \
    inline void MTEST_DETAIL_CAT(_mtest_param_fn_, id)::operator()(param_decl) const

#define MTEST_PARAMETERIZED(name, param_decl, ...) \
    MTEST_DETAIL_PARAMETERIZED_IMPL(__COUNTER__, name, param_decl, __VA_ARGS__)

#define MTEST_DETAIL_TYPED_IMPL(id, name, type_param, ...) \
    struct MTEST_DETAIL_CAT(_mtest_typed_fn_, id) { \
        template <typename type_param> \
        void operator()() const; \
    }; \
    [[maybe_unused]] static const ::mtest::detail::AutoRegistrar MTEST_DETAIL_CAT(_mtest_typed_reg_, id){ \
        ::mtest::detail::TypedTestTag{}, \
        ::mtest::StringView{(name)}, \
        MTEST_DETAIL_ACTIVE_SUITE_ID(), \
        ::mtest::detail::make_test_options(), \
        ::mtest::SourceLocation::current(), \
        ::mtest::TypeList<__VA_ARGS__>{}, \
        MTEST_DETAIL_CAT(_mtest_typed_fn_, id){} \
    }; \
    template <typename type_param> \
    inline void MTEST_DETAIL_CAT(_mtest_typed_fn_, id)::operator()() const

#define MTEST_TYPED(name, type_param, ...) \
    MTEST_DETAIL_TYPED_IMPL(__COUNTER__, name, type_param, __VA_ARGS__)

#define MTEST_TYPED_LIST(name, type_param, list_expr) \
    MTEST_TYPED(name, type_param, list_expr)

// Assertion macros
#define MTEST_EXPECT(...) \
    ((void)::mtest::detail::record_assertion( \
        (::mtest::detail::ExprLhs{} <= __VA_ARGS__), \
        ::mtest::FailureKind::expectation, \
        #__VA_ARGS__))

#define MTEST_REQUIRE(...) \
    ((void)::mtest::detail::record_assertion( \
        (::mtest::detail::ExprLhs{} <= __VA_ARGS__), \
        ::mtest::FailureKind::requirement, \
        #__VA_ARGS__))

#define MTEST_EXPECT_FALSE(...) \
    ((void)::mtest::detail::record_assertion_false( \
        (::mtest::detail::ExprLhs{} <= __VA_ARGS__), \
        ::mtest::FailureKind::expectation, \
        #__VA_ARGS__))

#define MTEST_REQUIRE_FALSE(...) \
    ((void)::mtest::detail::record_assertion_false( \
        (::mtest::detail::ExprLhs{} <= __VA_ARGS__), \
        ::mtest::FailureKind::requirement, \
        #__VA_ARGS__))

#define MTEST_EXPECT_EQ(lhs, rhs) ((void)::mtest::expect_eq((lhs), (rhs)))
#define MTEST_REQUIRE_EQ(lhs, rhs) (::mtest::require_eq((lhs), (rhs)))
#define MTEST_EXPECT_NE(lhs, rhs) ((void)::mtest::expect_ne((lhs), (rhs)))
#define MTEST_REQUIRE_NE(lhs, rhs) (::mtest::require_ne((lhs), (rhs)))
#define MTEST_EXPECT_LT(lhs, rhs) ((void)::mtest::expect_lt((lhs), (rhs)))
#define MTEST_REQUIRE_LT(lhs, rhs) (::mtest::require_lt((lhs), (rhs)))
#define MTEST_EXPECT_LE(lhs, rhs) ((void)::mtest::expect_le((lhs), (rhs)))
#define MTEST_REQUIRE_LE(lhs, rhs) (::mtest::require_le((lhs), (rhs)))
#define MTEST_EXPECT_GT(lhs, rhs) ((void)::mtest::expect_gt((lhs), (rhs)))
#define MTEST_REQUIRE_GT(lhs, rhs) (::mtest::require_gt((lhs), (rhs)))
#define MTEST_EXPECT_GE(lhs, rhs) ((void)::mtest::expect_ge((lhs), (rhs)))
#define MTEST_REQUIRE_GE(lhs, rhs) (::mtest::require_ge((lhs), (rhs)))
#define MTEST_EXPECT_NEAR(lhs, rhs, tol) ((void)::mtest::expect_near((lhs), (rhs), (tol)))
#define MTEST_REQUIRE_NEAR(lhs, rhs, tol) (::mtest::require_near((lhs), (rhs), (tol)))

#define MTEST_EXPECT_THAT(val, matcher) ((void)::mtest::expect((val), (matcher)))
#define MTEST_REQUIRE_THAT(val, matcher) (::mtest::require((val), (matcher)))

#define MTEST_EXPECT_THROWS(expr, ...) \
    ((void)::mtest::expect_throws __VA_OPT__(<__VA_ARGS__>) ([&] { expr; }, #expr))
#define MTEST_REQUIRE_THROWS(expr, ...) \
    (::mtest::require_throws __VA_OPT__(<__VA_ARGS__>) ([&] { expr; }, #expr))

#define MTEST_EXPECT_ANY_THROW(expr) \
    ((void)::mtest::expect_any_throw([&] { expr; }, #expr))
#define MTEST_REQUIRE_ANY_THROW(expr) \
    (::mtest::require_any_throw([&] { expr; }, #expr))

#define MTEST_EXPECT_NO_THROW(expr) \
    ((void)::mtest::expect_no_throw([&] { expr; }, #expr))
#define MTEST_REQUIRE_NO_THROW(expr) \
    (::mtest::require_no_throw([&] { expr; }, #expr))

#define MTEST_CONSTEXPR_EXPECT(...) \
    ((void)::mtest::constexpr_expect(static_cast<bool>(__VA_ARGS__), #__VA_ARGS__))
#define MTEST_CONSTEXPR_EXPECT_EQ(lhs, rhs) \
    ((void)::mtest::constexpr_expect_eq((lhs), (rhs), #lhs " == " #rhs))

#define MTEST_FAIL(...) (::mtest::fail(__VA_ARGS__))
#define MTEST_FATAL(...) (::mtest::fatal_fail(__VA_ARGS__))
#define MTEST_SKIP(...) (::mtest::skip(__VA_ARGS__))
#define MTEST_INFO(...) (::mtest::info(__VA_ARGS__))

#ifndef MTEST_NO_SHORT_MACROS
    #define SUITE_BEGIN MTEST_SUITE_BEGIN
    #define SUITE_END MTEST_SUITE_END
    #define TEST MTEST_TEST
    #define FIXTURE MTEST_FIXTURE
    #define SECTION MTEST_SECTION
    #define BEFORE_ALL MTEST_BEFORE_ALL
    #define AFTER_ALL MTEST_AFTER_ALL
    #define BEFORE_EACH MTEST_BEFORE_EACH
    #define AFTER_EACH MTEST_AFTER_EACH
    #define CONSTEXPR_TEST MTEST_CONSTEXPR_TEST
    #define PARAMETERIZED MTEST_PARAMETERIZED
    #define TYPED MTEST_TYPED
    #define EXPECT MTEST_EXPECT
    #define REQUIRE MTEST_REQUIRE
    #define EXPECT_FALSE MTEST_EXPECT_FALSE
    #define REQUIRE_FALSE MTEST_REQUIRE_FALSE
    #define EXPECT_EQ MTEST_EXPECT_EQ
    #define REQUIRE_EQ MTEST_REQUIRE_EQ
    #define EXPECT_NE MTEST_EXPECT_NE
    #define REQUIRE_NE MTEST_REQUIRE_NE
    #define EXPECT_LT MTEST_EXPECT_LT
    #define REQUIRE_LT MTEST_REQUIRE_LT
    #define EXPECT_LE MTEST_EXPECT_LE
    #define REQUIRE_LE MTEST_REQUIRE_LE
    #define EXPECT_GT MTEST_EXPECT_GT
    #define REQUIRE_GT MTEST_REQUIRE_GT
    #define EXPECT_GE MTEST_EXPECT_GE
    #define REQUIRE_GE MTEST_REQUIRE_GE
    #define EXPECT_NEAR MTEST_EXPECT_NEAR
    #define REQUIRE_NEAR MTEST_REQUIRE_NEAR
    #define EXPECT_THAT MTEST_EXPECT_THAT
    #define REQUIRE_THAT MTEST_REQUIRE_THAT
    #define EXPECT_THROWS MTEST_EXPECT_THROWS
    #define REQUIRE_THROWS MTEST_REQUIRE_THROWS
    #define EXPECT_NO_THROW MTEST_EXPECT_NO_THROW
    #define REQUIRE_NO_THROW MTEST_REQUIRE_NO_THROW
    #define FAIL MTEST_FAIL
    #define FATAL MTEST_FATAL
    #define SKIP MTEST_SKIP
    #define INFO MTEST_INFO

    // Legacy compatibility aliases
    #define TEST_CASE MTEST_CASE
    #define TEST_FIXTURE MTEST_FIXTURE
    #define PARAMETERIZED_TEST MTEST_PARAMETERIZED
    #define TYPED_TEST MTEST_TYPED
    #define TYPED_TEST_LIST MTEST_TYPED_LIST
    #define CONSTEXPR_EXPECT MTEST_CONSTEXPR_EXPECT
    #define CONSTEXPR_EXPECT_EQ MTEST_CONSTEXPR_EXPECT_EQ
    #define EXPECT_ANY_THROW MTEST_EXPECT_ANY_THROW
    #define REQUIRE_ANY_THROW MTEST_REQUIRE_ANY_THROW
    #define FATAL_FAIL MTEST_FATAL
#endif

#endif // MTEST_MACROS_HPP
