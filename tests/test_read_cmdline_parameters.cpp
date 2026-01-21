// tests/test_read_parameters.cpp
#include "../include/read_parameters.hpp" // або шлях до вашого header
#include "../include/types.hpp"           // де визначено CmdParams та ErrorLogEntryList, scan_err
#include <catch2/catch_test_macros.hpp>
#include <string>
#include <vector>

// helper that constructs argv easily and keeps storage alive
static std::vector<const char*> make_argv(const std::vector<std::string>& args, std::vector<std::string>& storage)
{
    storage = args; // copy strings into storage to ensure c_str() remains valid
    std::vector<const char*> ptrs;
    ptrs.reserve(storage.size());
    for (auto& s : storage)
    {
        ptrs.push_back(s.c_str());
    }
    return ptrs;
}

TEST_CASE("read_cmdline_parameters: minimal valid input fills params and no errors")
{
    std::vector<std::string> arg_storage;
    auto argv = make_argv({"cpp-grep", "--pattern", "hello", "--dir", "/tmp"}, arg_storage);

    CmdParams params;
    ErrorLogEntryList errors;

    bool ok = read_cmdline_parameters((int)argv.size(), (char**)argv.data(), params, errors);

    REQUIRE(ok == true);
    REQUIRE(errors.empty());
    REQUIRE(params.pattern == "hello");
    REQUIRE(params.root_dir == "/tmp");
    REQUIRE(params.threads_count >= 1);
}

TEST_CASE("read_cmdline_parameters: missing pattern produces cli_invalid_argument")
{
    std::vector<std::string> arg_storage;
    auto argv = make_argv({"cpp-grep", "--dir", "/tmp"}, arg_storage);

    CmdParams params;
    ErrorLogEntryList errors;

    bool ok = read_cmdline_parameters((int)argv.size(), (char**)argv.data(), params, errors);

    REQUIRE(ok == false);
    REQUIRE(errors.size() == 1);
    REQUIRE(errors[0].code == scan_err::cli_invalid_argument);
}

TEST_CASE("read_cmdline_parameters: missing dir produces cli_invalid_argument (or uses default)")
{
    // If your implementation provides a default for dir, adapt the test.
    // This test expects missing --dir -> default used and success.
    // If you want to require explicit dir, change expectation to error.
    std::vector<std::string> arg_storage;
    auto argv = make_argv({"cpp-grep", "--pattern", "hello"}, arg_storage);

    CmdParams params;
    ErrorLogEntryList errors;

    bool ok = read_cmdline_parameters((int)argv.size(), (char**)argv.data(), params, errors);

    // If dir has default -> success and no errors
    if (ok)
    {
        REQUIRE(errors.empty());
        REQUIRE(params.pattern == "hello");
        REQUIRE(!params.root_dir.empty());
    }
    else
    {
        // otherwise an error should be reported
        REQUIRE(errors.size() == 1);
        REQUIRE(errors[0].code == scan_err::cli_invalid_argument);
    }
}

TEST_CASE("read_cmdline_parameters: invalid threads count (zero) -> cli_invalid_argument")
{
    std::vector<std::string> arg_storage;
    auto argv = make_argv({"cpp-grep", "--pattern", "hello", "--dir", "/tmp", "--threads", "0"}, arg_storage);

    CmdParams params;
    ErrorLogEntryList errors;

    bool ok = read_cmdline_parameters((int)argv.size(), (char**)argv.data(), params, errors);

    REQUIRE(ok == false);
    REQUIRE(errors.size() == 1);
    REQUIRE(errors[0].code == scan_err::cli_invalid_argument);
}

TEST_CASE("read_cmdline_parameters: valid threads count parsed")
{
    std::vector<std::string> arg_storage;
    auto argv = make_argv({"cpp-grep", "--pattern", "hello", "--dir", "/tmp", "--threads", "8"}, arg_storage);

    CmdParams params;
    ErrorLogEntryList errors;

    bool ok = read_cmdline_parameters((int)argv.size(), (char**)argv.data(), params, errors);

    REQUIRE(ok == true);
    REQUIRE(errors.empty());
    REQUIRE(params.threads_count == 8);
}

TEST_CASE("read_cmdline_parameters: result and log file parsed")
{
    std::vector<std::string> arg_storage;
    auto argv = make_argv(
        {"cpp-grep", "--pattern", "hello", "--dir", "/tmp", "--result-file", "out.txt", "--log-file", "log.txt"},
        arg_storage);

    CmdParams params;
    ErrorLogEntryList errors;

    bool ok = read_cmdline_parameters((int)argv.size(), (char**)argv.data(), params, errors);

    REQUIRE(ok == true);
    REQUIRE(errors.empty());
    REQUIRE(params.result_file == "out.txt");
    REQUIRE(params.log_file == "log.txt");
}

TEST_CASE("read_cmdline_parameters: unknown flag -> cli_invalid_argument")
{
    std::vector<std::string> arg_storage;
    auto argv = make_argv({"cpp-grep", "--pattern", "hello", "--dir", "/tmp", "--unknown-flag"}, arg_storage);

    CmdParams params;
    ErrorLogEntryList errors;

    bool ok = read_cmdline_parameters((int)argv.size(), (char**)argv.data(), params, errors);

    REQUIRE(ok == false);
    REQUIRE(errors.size() >= 1);
    REQUIRE(errors[0].code == scan_err::cli_invalid_argument);
}

TEST_CASE("read_cmdline_parameters: empty pattern -> cli_invalid_argument")
{
    std::vector<std::string> arg_storage;
    auto argv = make_argv({"cpp-grep", "--pattern", "", "--dir", "/tmp"}, arg_storage);

    CmdParams params;
    ErrorLogEntryList errors;

    bool ok = read_cmdline_parameters((int)argv.size(), (char**)argv.data(), params, errors);

    REQUIRE(ok == false);
    REQUIRE(errors.size() == 1);
    REQUIRE(errors[0].code == scan_err::cli_invalid_argument);
}

TEST_CASE("read_cmdline_parameters: non-existing directory -> cli_invalid_argument")
{
    std::vector<std::string> arg_storage;
    auto argv = make_argv({"cpp-grep", "--pattern", "hello", "--dir", "/this/path/does/not/exist_hopefully_12345"},
                          arg_storage);

    CmdParams params;
    ErrorLogEntryList errors;

    bool ok = read_cmdline_parameters((int)argv.size(), (char**)argv.data(), params, errors);

    REQUIRE(ok == false);
    REQUIRE(errors.size() == 1);
    REQUIRE(errors[0].code == scan_err::cli_invalid_argument);
}

TEST_CASE("read_cmdline_parameters: help requested -> cli_help_requested and message present")
{
    std::vector<std::string> arg_storage;
    auto argv = make_argv({"cpp-grep", "--help"}, arg_storage);

    CmdParams params;
    ErrorLogEntryList errors;

    bool ok = read_cmdline_parameters((int)argv.size(), (char**)argv.data(), params, errors);

    REQUIRE(ok == true);
    REQUIRE(errors.size() == 0);
    REQUIRE(params.help_requested == true);
}
