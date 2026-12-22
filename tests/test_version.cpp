#include <mtest/version.hpp>
#include <mtest/macros.hpp>

#if !defined(MTEST_VERSION_MAJOR) || !defined(MTEST_VERSION_MINOR) || \
    !defined(MTEST_VERSION_PATCH) || !defined(MTEST_VERSION_STRING) || \
    !defined(MTEST_VERSION) || !defined(MTEST_VERSION_ENCODE) || \
    !defined(MTEST_VERSION_AT_LEAST)
    #error "<mtest/version.hpp> must define all MTEST_VERSION* preprocessor macros"
#endif

#if MTEST_VERSION != MTEST_VERSION_ENCODE(MTEST_VERSION_MAJOR, MTEST_VERSION_MINOR, MTEST_VERSION_PATCH)
    #error "MTEST_VERSION must match MTEST_VERSION_ENCODE(MAJOR, MINOR, PATCH)"
#endif

#if !MTEST_VERSION_AT_LEAST(0, 1, 0)
    #error "MTEST_VERSION_AT_LEAST(0, 1, 0) must be true"
#endif

#if MTEST_VERSION_AT_LEAST(999, 0, 0)
    #error "MTEST_VERSION_AT_LEAST(999, 0, 0) must be false"
#endif

import mtest;
import std;

namespace {

static_assert(mtest::version_major == MTEST_VERSION_MAJOR);
static_assert(mtest::version_minor == MTEST_VERSION_MINOR);
static_assert(mtest::version_patch == MTEST_VERSION_PATCH);
static_assert(mtest::version_string == MTEST_VERSION_STRING);
static_assert(mtest::version() == mtest::Version{mtest::version_major, mtest::version_minor, mtest::version_patch});
static_assert(mtest::version_at_least(0, 1, 0));
static_assert(!mtest::version_at_least(999, 0, 0));

// Strict ordering and SemVer compatibility checks
static_assert(mtest::Version{0, 1, 0} < mtest::Version{0, 1, 1});
static_assert(mtest::Version{0, 1, 9} < mtest::Version{0, 2, 0});
static_assert(mtest::Version{0, 9, 9} < mtest::Version{1, 0, 0});

static_assert(mtest::Version{0, 1, 2}.is_compatible_with(0, 1, 0));
static_assert(!mtest::Version{0, 2, 0}.is_compatible_with(0, 1, 0));
static_assert(!mtest::Version{0, 1, 0}.is_compatible_with(0, 1, 1));

static_assert(mtest::Version{1, 3, 0}.is_compatible_with(1, 2, 5));
static_assert(!mtest::Version{2, 0, 0}.is_compatible_with(1, 0, 0));
static_assert(!mtest::Version{1, 1, 9}.is_compatible_with(1, 2, 0));

} // namespace

SUITE_BEGIN("versioning", "[version]")

CONSTEXPR_TEST("constexpr Version formatting and comparisons", "[constexpr][version]", [] {
    EXPECT_EQ(mtest::version().to_string(), mtest::version_string);
    mtest::expect_eq(mtest::Version{0, 0, 0}.to_string(), "0.0.0");
    mtest::expect_eq(mtest::Version{1, 2, 3}.to_string(), "1.2.3");
    mtest::expect_eq(mtest::Version{12, 345, 6789}.to_string(), "12.345.6789");
    EXPECT(mtest::version().is_at_least(0, 1, 0));
    EXPECT(mtest::version().is_compatible_with(mtest::version()));
});

TEST("runtime version API matches preprocessor macros and stringify") {
    const auto ver = mtest::version();
    EXPECT_EQ(ver.major, static_cast<std::uint32_t>(MTEST_VERSION_MAJOR));
    EXPECT_EQ(ver.minor, static_cast<std::uint32_t>(MTEST_VERSION_MINOR));
    EXPECT_EQ(ver.patch, static_cast<std::uint32_t>(MTEST_VERSION_PATCH));
    EXPECT_EQ(mtest::version_string, MTEST_VERSION_STRING);
    EXPECT_EQ(ver.to_string(), mtest::version_string);
    EXPECT_EQ(mtest::stringify(ver), mtest::version_string);
    EXPECT_EQ(mtest::stringify(mtest::Version{2, 10, 4}), "2.10.4");
}

SUITE_END()
