export module mtest:runner;

import std;
import :types;

export namespace mtest {

std::expected<RunOptions, std::string> parse_args(int argc, char** argv);
int run_all(const RunOptions& opts);
int run_all(int argc, char** argv);

} // namespace mtest
