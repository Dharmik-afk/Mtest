import mtest;
import semver;
import std;

using namespace mtest;

namespace {

struct IsStableVersion {
    bool match(const semver::SemVer& v) const noexcept {
        return v.major >= 1 && v.prerelease.empty();
    }

    std::string describe() const {
        return "is a stable release (>= 1.0.0 without prerelease)";
    }

    std::string describe_mismatch(const semver::SemVer& v) const {
        return std::format("{}.{}.{}{} is not a stable release",
                           v.major,
                           v.minor,
                           v.patch,
                           v.prerelease.empty() ? "" : "-" + v.prerelease);
    }
};

static_assert(Matcher<IsStableVersion, semver::SemVer>);

} // namespace

template <>
struct std::formatter<semver::SemVer> : std::formatter<std::string> {
    auto format(const semver::SemVer& v, auto& ctx) const {
        std::string text = std::format("{}.{}.{}", v.major, v.minor, v.patch);
        if (!v.prerelease.empty()) {
            text += "-";
            text += v.prerelease;
        }
        return std::formatter<std::string>::format(text, ctx);
    }
};

namespace {

const Suite matchers_suite("matchers_example", "[matchers]", [] {
    test("comparison, tolerance, boolean, and pointer matchers", [] {
        expect(42, eq(42));
        expect(42, ne(99));
        expect(5, lt(10));
        expect(10, le(10));
        expect(15, gt(10));
        expect(10, ge(10));
        expect(3.1415, near(3.14, 0.01));
        expect(true, is_true());
        expect(false, is_false());

        int value = 7;
        int* ptr = &value;
        int* null_ptr = nullptr;
        expect(null_ptr, is_null());
        require(ptr, not_null());
    });

    test("string and range matchers", [] {
        const std::string tag = "v2.4.0-rc1";
        expect(tag, starts_with("v2."));
        expect(tag, contains("4.0"));
        expect(tag, ends_with("rc1"));

        const std::vector<int> majors{1, 2, 3};
        expect(majors, size_is(3uz));
        expect(majors, contains(2));
        expect(majors, each(ge(1)));
        expect(std::vector<int>{}, is_empty());
    });

    test("optional, expected, and combinator matchers", [] {
        const auto ok = semver::parse("1.4.2");
        const auto pre = semver::parse("2.0.0-alpha");
        const auto bad = semver::parse("1.2");

        require(ok, has_value());
        expect(ok, has_value(IsStableVersion{}));
        expect(pre, has_value(not_(IsStableVersion{})));
        expect(bad, has_error(eq(semver::ParseError::missing_component)));

        expect(semver::major_if_stable(*ok), has_value(all_of(ge(1), lt(10))));
        expect(semver::major_if_stable(*pre), not_(has_value()));
        expect(ok->minor, any_of(eq(0), eq(4)));
    });

    test("std::formatter integrates automatically with stringify", [] {
        const auto v = semver::parse("3.1.0-beta");
        require(v, has_value());
        expect_eq(stringify(*v), "3.1.0-beta");
    });
});

} // namespace
