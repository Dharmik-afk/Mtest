#pragma once
#ifndef MTEST_MACROS_HPP
#define MTEST_MACROS_HPP

// Pure preprocessor header: no #includes, no C++ declarations, no std:: spellings.
// When included inside a C++23 module unit (.cppm), place in the Global Module Fragment (`module;`).

#define MTEST_DETAIL_CAT_IMPL(a, b) a##b
#define MTEST_DETAIL_CAT(a, b) MTEST_DETAIL_CAT_IMPL(a, b)

#define MTEST_DETAIL_ACTIVE_SUITE() \
    ([]() consteval noexcept -> ::mtest::string_view { \
        using namespace ::mtest::detail::suite_fallback; \
        return mtest_active_suite(); \
    }())

#define MTEST_SUITE_BEGIN(name) \
    namespace MTEST_DETAIL_CAT(_mtest_suite_ns_, __COUNTER__) { \
    consteval ::mtest::string_view mtest_active_suite() noexcept { \
        return (name); \
    }

#define MTEST_SUITE_END() }

#define MTEST_DETAIL_CASE_IMPL(id, name, ...) \
    static void MTEST_DETAIL_CAT(_mtest_case_fn_, id)(); \
    [[maybe_unused]] static const ::mtest::detail::auto_registrar MTEST_DETAIL_CAT(_mtest_case_reg_, id){ \
        ::mtest::string_view{(name)}, \
        MTEST_DETAIL_ACTIVE_SUITE(), \
        ::mtest::detail::make_test_options(__VA_ARGS__), \
        ::mtest::source_location::current(), \
        &MTEST_DETAIL_CAT(_mtest_case_fn_, id) \
    }; \
    static void MTEST_DETAIL_CAT(_mtest_case_fn_, id)()

#define MTEST_CASE(name, ...) \
    MTEST_DETAIL_CASE_IMPL(__COUNTER__, name __VA_OPT__(,) __VA_ARGS__)

#define MTEST_TEST(name, ...) \
    MTEST_CASE(name __VA_OPT__(,) __VA_ARGS__)

#define MTEST_DETAIL_FIXTURE_IMPL(id, FixtureType, name, ...) \
    struct MTEST_DETAIL_CAT(_mtest_fix_case_, id) : FixtureType { \
        void _mtest_run(); \
    }; \
    [[maybe_unused]] static const ::mtest::detail::auto_registrar MTEST_DETAIL_CAT(_mtest_fix_reg_, id){ \
        ::mtest::string_view{(name)}, \
        MTEST_DETAIL_ACTIVE_SUITE(), \
        ::mtest::detail::make_test_options(__VA_ARGS__), \
        ::mtest::source_location::current(), \
        []() { \
            MTEST_DETAIL_CAT(_mtest_fix_case_, id) _mtest_instance; \
            _mtest_instance._mtest_run(); \
        } \
    }; \
    inline void MTEST_DETAIL_CAT(_mtest_fix_case_, id)::_mtest_run()

#define MTEST_FIXTURE(FixtureType, name, ...) \
    MTEST_DETAIL_FIXTURE_IMPL(__COUNTER__, FixtureType, name __VA_OPT__(,) __VA_ARGS__)

#define MTEST_SECTION(name) \
    if (const ::mtest::detail::section_guard MTEST_DETAIL_CAT(_mtest_sec_, __COUNTER__){(name)})

#define MTEST_DETAIL_CONSTEXPR_TEST_IMPL(id, name, ...) \
    [[maybe_unused]] static const ::mtest::detail::auto_registrar MTEST_DETAIL_CAT(_mtest_cx_reg_, id){ \
        ::mtest::detail::constexpr_test_tag{}, \
        ::mtest::string_view{(name)}, \
        MTEST_DETAIL_ACTIVE_SUITE(), \
        ::mtest::detail::make_test_options(), \
        ::mtest::source_location::current(), \
        __VA_ARGS__ \
    }

#define MTEST_CONSTEXPR_TEST(name, ...) \
    MTEST_DETAIL_CONSTEXPR_TEST_IMPL(__COUNTER__, name, __VA_ARGS__)

#define MTEST_DETAIL_PARAMETERIZED_IMPL(id, name, param_decl, ...) \
    struct MTEST_DETAIL_CAT(_mtest_param_fn_, id) { \
        void operator()(param_decl) const; \
    }; \
    [[maybe_unused]] static const ::mtest::detail::auto_registrar MTEST_DETAIL_CAT(_mtest_param_reg_, id){ \
        ::mtest::detail::parameterized_test_tag{}, \
        ::mtest::string_view{(name)}, \
        MTEST_DETAIL_ACTIVE_SUITE(), \
        ::mtest::detail::make_test_options(), \
        ::mtest::source_location::current(), \
        ::mtest::detail::make_params(__VA_ARGS__), \
        MTEST_DETAIL_CAT(_mtest_param_fn_, id){} \
    }; \
    inline void MTEST_DETAIL_CAT(_mtest_param_fn_, id)::operator()(param_decl) const

#define MTEST_PARAMETERIZED(name, param_decl, ...) \
    MTEST_DETAIL_PARAMETERIZED_IMPL(__COUNTER__, name, param_decl, __VA_ARGS__)

#define MTEST_DETAIL_TYPED_IMPL(id, name, TypeParam, ...) \
    struct MTEST_DETAIL_CAT(_mtest_typed_fn_, id) { \
        template <typename TypeParam> \
        void operator()() const; \
    }; \
    [[maybe_unused]] static const ::mtest::detail::auto_registrar MTEST_DETAIL_CAT(_mtest_typed_reg_, id){ \
        ::mtest::detail::typed_test_tag{}, \
        ::mtest::string_view{(name)}, \
        MTEST_DETAIL_ACTIVE_SUITE(), \
        ::mtest::detail::make_test_options(), \
        ::mtest::source_location::current(), \
        ::mtest::type_list<__VA_ARGS__>{}, \
        MTEST_DETAIL_CAT(_mtest_typed_fn_, id){} \
    }; \
    template <typename TypeParam> \
    inline void MTEST_DETAIL_CAT(_mtest_typed_fn_, id)::operator()() const

#define MTEST_TYPED(name, TypeParam, ...) \
    MTEST_DETAIL_TYPED_IMPL(__COUNTER__, name, TypeParam, __VA_ARGS__)

#define MTEST_DETAIL_TYPED_LIST_IMPL(id, name, TypeParam, list_expr) \
    struct MTEST_DETAIL_CAT(_mtest_typed_list_fn_, id) { \
        template <typename TypeParam> \
        void operator()() const; \
    }; \
    [[maybe_unused]] static const ::mtest::detail::auto_registrar MTEST_DETAIL_CAT(_mtest_typed_list_reg_, id){ \
        ::mtest::detail::typed_test_tag{}, \
        ::mtest::string_view{(name)}, \
        MTEST_DETAIL_ACTIVE_SUITE(), \
        ::mtest::detail::make_test_options(), \
        ::mtest::source_location::current(), \
        list_expr{}, \
        MTEST_DETAIL_CAT(_mtest_typed_list_fn_, id){} \
    }; \
    template <typename TypeParam> \
    inline void MTEST_DETAIL_CAT(_mtest_typed_list_fn_, id)::operator()() const

#define MTEST_TYPED_LIST(name, TypeParam, list_expr) \
    MTEST_DETAIL_TYPED_LIST_IMPL(__COUNTER__, name, TypeParam, list_expr)

// Assertion macros
#define MTEST_EXPECT(...) \
    ((void)::mtest::detail::record_assertion( \
        (::mtest::detail::expr_lhs{} <= __VA_ARGS__), \
        ::mtest::failure_kind::expectation, \
        #__VA_ARGS__))

#define MTEST_REQUIRE(...) \
    ((void)::mtest::detail::record_assertion( \
        (::mtest::detail::expr_lhs{} <= __VA_ARGS__), \
        ::mtest::failure_kind::requirement, \
        #__VA_ARGS__))

#define MTEST_EXPECT_FALSE(...) \
    ((void)::mtest::detail::record_assertion_false( \
        (::mtest::detail::expr_lhs{} <= __VA_ARGS__), \
        ::mtest::failure_kind::expectation, \
        #__VA_ARGS__))

#define MTEST_REQUIRE_FALSE(...) \
    ((void)::mtest::detail::record_assertion_false( \
        (::mtest::detail::expr_lhs{} <= __VA_ARGS__), \
        ::mtest::failure_kind::requirement, \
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

#define MTEST_EXPECT_THAT(val, matcher) ((void)::mtest::expect_that((val), (matcher)))
#define MTEST_REQUIRE_THAT(val, matcher) (::mtest::require_that((val), (matcher)))

#define MTEST_EXPECT_THROWS(expr, ExcType) \
    ((void)::mtest::expect_throws<ExcType>([&] { expr; }, #expr))
#define MTEST_REQUIRE_THROWS(expr, ExcType) \
    (::mtest::require_throws<ExcType>([&] { expr; }, #expr))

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

#define MTEST_FAIL(msg) (::mtest::fail((msg)))
#define MTEST_FATAL(msg) (::mtest::fatal_fail((msg)))
#define MTEST_SKIP(reason) (::mtest::skip((reason)))
#define MTEST_INFO(msg) (::mtest::info((msg)))

#ifdef MTEST_SHORT_MACROS
    #define SUITE_BEGIN MTEST_SUITE_BEGIN
    #define SUITE_END MTEST_SUITE_END
    #define TEST_CASE MTEST_CASE
    #define TEST_FIXTURE MTEST_FIXTURE
    #define SECTION MTEST_SECTION
    #define CONSTEXPR_TEST MTEST_CONSTEXPR_TEST
    #define PARAMETERIZED_TEST MTEST_PARAMETERIZED
    #define TYPED_TEST MTEST_TYPED
    #define TYPED_TEST_LIST MTEST_TYPED_LIST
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
    #define EXPECT_ANY_THROW MTEST_EXPECT_ANY_THROW
    #define REQUIRE_ANY_THROW MTEST_REQUIRE_ANY_THROW
    #define EXPECT_NO_THROW MTEST_EXPECT_NO_THROW
    #define REQUIRE_NO_THROW MTEST_REQUIRE_NO_THROW
    #define CONSTEXPR_EXPECT MTEST_CONSTEXPR_EXPECT
    #define CONSTEXPR_EXPECT_EQ MTEST_CONSTEXPR_EXPECT_EQ
    #define FAIL MTEST_FAIL
    #define FATAL_FAIL MTEST_FATAL
    #define SKIP MTEST_SKIP
    #define INFO MTEST_INFO
#endif

#endif // MTEST_MACROS_HPP
