#include <catch2/catch_test_macros.hpp>

#include "../include/search_files.hpp"
#include "temp_utils.hpp"

#ifdef __linux__
#include <unistd.h>
#endif

TEST_CASE("process_file internal API: empty pattern matches every line once")
{
    TempFile temp("t_empty_pattern.txt");
    temp.write("first\n"
               "second\n"
               "third\n");

    ProcessFileResult res = process_file(temp.path, "");

    REQUIRE_FALSE(res.error.has_value());
    const auto& matches = res.matched_lines;
    REQUIRE(res.total_matches == 3);
    REQUIRE(matches.size() == 3);
}

TEST_CASE("process_file: one match first line")
{
    TempFile temp("t1.txt");
    temp.write("hello\nworld\n");

    ProcessFileResult res = process_file(temp.path, "hello");

    REQUIRE(res.error == std::nullopt);
    const auto& matches = res.matched_lines;
    REQUIRE(matches.size() == 1);
    REQUIRE(res.total_matches == 1);
    REQUIRE(matches.at(0).first == 1);
    REQUIRE(matches.at(0).second == "hello");
}

TEST_CASE("process_file: pattern present only as partial token")
{
    TempFile temp("t_partial.txt");
    temp.write("helloworld\n"
               "hello world\n");

    ProcessFileResult res = process_file(temp.path, "hello ");

    REQUIRE_FALSE(res.error.has_value());
    const auto& matches = res.matched_lines;
    REQUIRE(matches.size() == 1);
    REQUIRE(res.total_matches == 1);

    REQUIRE(matches[0].first == 2);
    REQUIRE(matches[0].second == "hello world");
}

TEST_CASE("process_file: multiple matches in one line")
{
    TempFile temp("t2.txt");
    temp.write("hello world; hello world; hello world;\n");

    ProcessFileResult res = process_file(temp.path, "hello");

    REQUIRE_FALSE(res.error.has_value());
    const auto& matches = res.matched_lines;
    REQUIRE(matches.size() == 1);
    REQUIRE(res.total_matches == 3);
    REQUIRE(matches[0].first == 1);
    REQUIRE(matches[0].second == "hello world; hello world; hello world;");
}

TEST_CASE("process_file: multiple matches in multiple lines")
{
    TempFile temp("t3.txt");
    temp.write("first hello world\n"
               "no world\n"
               "second hello world\n");

    ProcessFileResult res = process_file(temp.path, "hello");

    REQUIRE_FALSE(res.error.has_value());
    const auto& matches = res.matched_lines;
    REQUIRE(matches.size() == 2);
    REQUIRE(res.total_matches == 2);


    REQUIRE(matches[0].first == 1);
    REQUIRE(matches[0].second == "first hello world");

    REQUIRE(matches[1].first == 3);
    REQUIRE(matches[1].second == "second hello world");
}

TEST_CASE("process_file: multiple matches in every line")
{
    TempFile temp("t3.txt");
    temp.write("first hello world; second hello world; third hello world;\n"
               "fourth hello world; fifth hello world\n"
               "sixs hello world; seventh hello world; eights hello world; ninth hello world;\n");

    ProcessFileResult res = process_file(temp.path, "hello");

    REQUIRE_FALSE(res.error.has_value());
    const auto& matches = res.matched_lines;
    REQUIRE(matches.size() == 3);
    REQUIRE(res.total_matches == 9);


    REQUIRE(matches[0].first == 1);
    REQUIRE(matches[0].second == "first hello world; second hello world; third hello world;");

    REQUIRE(matches[1].first == 2);
    REQUIRE(matches[1].second == "fourth hello world; fifth hello world");

    REQUIRE(matches[2].first == 3);
    REQUIRE(matches[2].second == "sixs hello world; seventh hello world; eights hello world; ninth hello world;");
}

TEST_CASE("process_file: pattern contains special characters")
{
    TempFile temp("t_special.txt");
    temp.write("a.c\n"
               "a*c\n"
               "a[c]\n");

    ProcessFileResult res = process_file(temp.path, "a*c");

    REQUIRE_FALSE(res.error.has_value());
    const auto& matches = res.matched_lines;
    REQUIRE(matches.size() == 1);
    REQUIRE(matches[0].second == "a*c");
}

TEST_CASE("process_file: no matches")
{
    TempFile temp("t4.txt");
    temp.write("aaa\nbbb\nccc\n");

    ProcessFileResult res = process_file(temp.path, "hello");

    REQUIRE_FALSE(res.error.has_value());
    const auto& matches = res.matched_lines;
    REQUIRE(matches.empty());
}

TEST_CASE("process_file: empty file")
{
    TempFile temp("t5.txt");
    temp.write("");

    ProcessFileResult res = process_file(temp.path, "hello");

    REQUIRE_FALSE(res.error.has_value());
    const auto& matches = res.matched_lines;
    REQUIRE(matches.empty());
}

TEST_CASE("process_file: missing file")
{
    ProcessFileResult res = process_file("no_such_file_123.txt", "hello");

    REQUIRE(res.matched_lines.empty());
    REQUIRE(res.error.has_value());
}

TEST_CASE("process_file: returns error for unreadable file")
{
    TempDir dir("unreadable_file_test");

    auto file_path = dir.path / "secret.txt";
    {
        std::ofstream out(file_path);
        out << "this should not be readable";
    }

#ifdef __linux__
    fs::permissions(file_path, fs::perms::none, fs::perm_options::replace);
    PermissionRestoreGuard restore_permissions{file_path, fs::perms::owner_all};
#endif

    ProcessFileResult res = process_file(file_path, "secret");

#ifdef __linux__
    if (std::getenv("CI") != nullptr || geteuid() == 0)
    {
        SUCCEED(); // root in CI may still open the file
    }
    else
    {
        REQUIRE(res.matched_lines.empty());
        const auto error = res.error;
        REQUIRE(error.has_value());
        REQUIRE((*error).code == scan_err::file_open_failure);
    }
#else
    // On Windows perms don't behave reliably
    REQUIRE(res.matched_lines.empty());
#endif

}

// ── Threshold hybrid tests ─────────────────────────────────────────────

TEST_CASE("process_file: file above threshold uses streaming path")
{
    // Build ~2MB file (> BULK_READ_THRESHOLD) with a pattern line in the middle
    const std::string filler(80, 'x');
    std::string content;
    content.reserve(2 * 1024 * 1024);

    constexpr int HALF = 13000;
    for (int i = 0; i < HALF; ++i) { content += filler; content += '\n'; }
    content += "findme\n";
    for (int i = 0; i < HALF; ++i) { content += filler; content += '\n'; }

    TempFile temp("t_large_streaming.txt");
    temp.write(content);

    ProcessFileResult res = process_file(temp.path, "findme");

    REQUIRE_FALSE(res.error.has_value());
    REQUIRE(res.total_matches == 1);
    REQUIRE(res.matched_lines.size() == 1);
    REQUIRE(res.matched_lines[0].first == HALF + 1);
    REQUIRE(res.matched_lines[0].second == "findme");
}

TEST_CASE("process_file: threshold boundary — exactly 1MB uses bulk-read")
{
    constexpr size_t THRESHOLD = BULK_READ_THRESHOLD;  // 1 * 1024 * 1024
    std::string content(THRESHOLD, 'x');
    content.replace(0, 5, "hello");

    TempFile temp("t_threshold_exact.bin");
    temp.write(content);

    ProcessFileResult res = process_file(temp.path, "hello");

    REQUIRE_FALSE(res.error.has_value());
    REQUIRE(res.total_matches == 1);
    REQUIRE(res.matched_lines.size() == 1);
    REQUIRE(res.matched_lines[0].first == 1);
    REQUIRE(res.matched_lines[0].second.find("hello") != std::string::npos);
}

TEST_CASE("process_file: threshold boundary — 1MB+1 uses streaming")
{
    constexpr size_t THRESHOLD = BULK_READ_THRESHOLD;
    std::string content(THRESHOLD + 1, 'x');
    // Pattern at the very end, past the 1 MB mark
    content.replace(THRESHOLD + 1 - 5, 5, "world");

    TempFile temp("t_threshold_plus_one.bin");
    temp.write(content);

    ProcessFileResult res = process_file(temp.path, "world");

    REQUIRE_FALSE(res.error.has_value());
    REQUIRE(res.total_matches == 1);
    REQUIRE(res.matched_lines.size() == 1);
    REQUIRE(res.matched_lines[0].first == 1);
}

TEST_CASE("process_file: file without trailing newline")
{
    TempFile temp("t_no_trailing_nl.txt");
    temp.write("hello\nworld");

    ProcessFileResult res = process_file(temp.path, "world");

    REQUIRE_FALSE(res.error.has_value());
    REQUIRE(res.total_matches == 1);
    REQUIRE(res.matched_lines.size() == 1);
    REQUIRE(res.matched_lines[0].first == 2);
    REQUIRE(res.matched_lines[0].second == "world");
}

TEST_CASE("process_file: CRLF line endings preserve carriage return")
{
    TempFile temp("t_crlf.txt");
    temp.write("hello\r\nworld\r\n");

    ProcessFileResult res = process_file(temp.path, "hello");

    REQUIRE_FALSE(res.error.has_value());
    REQUIRE(res.total_matches == 1);
    REQUIRE(res.matched_lines.size() == 1);
    REQUIRE(res.matched_lines[0].first == 1);
    // \r is preserved in line content (binary mode in both Path A and Path B)
    REQUIRE(res.matched_lines[0].second == "hello\r");
}
