module mtest:platform;

import std;

namespace mtest::detail::platform {

bool stdout_is_tty() noexcept;
bool has_non_empty_env(const char* name) noexcept;
bool term_is_dumb() noexcept;

void install_crash_handlers() noexcept;
void uninstall_crash_handlers() noexcept;
void set_active_crash_context(std::string_view test_id, std::string_view section_name) noexcept;
void clear_active_crash_context() noexcept;

} // namespace mtest::detail::platform
