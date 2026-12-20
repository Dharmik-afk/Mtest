export module mtest:runner;

import std;
import :types;

export namespace mtest {

std::expected<run_options, std::string> parse_args(int argc, char** argv);
int run_all(const run_options& opts);
int run_all(int argc, char** argv);

} // namespace mtest
