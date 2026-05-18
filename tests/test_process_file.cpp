#include <catch2/catch_test_macros.hpp>

#include "../include/search_files.hpp"
#include "temp_utils.hpp"

TEST_CASE("process_file internal API: empty pattern matches every line once")
{
    TempFile temp("t_empty_pattern.txt");
    temp.write("first\n"
               "second\n"
               "third\n");

    ProcessFileResult res = process_file(temp.path, "");

    REQUIRE_FALSE(res.error.has_value());
    REQUIRE(res.matched_lines.has_value());
    REQUIRE(res.total_matches == 3);
    REQUIRE(res.matched_lines->size() == 3);
}

TEST_CASE("process_file: one match first line")
{
    TempFile temp("t1.txt");
    temp.write("hello\nworld\n");

    ProcessFileResult res = process_file(temp.path, "hello");

    REQUIRE(res.error == std::nullopt);
    REQUIRE(res.matched_lines.has_value());
    REQUIRE(res.matched_lines->size() == 1);
    REQUIRE(res.total_matches == 1);
    REQUIRE(res.matched_lines->at(0).first == 1);
    REQUIRE(res.matched_lines->at(0).second == "hello");
}

TEST_CASE("process_file: pattern present only as partial token")
{
    TempFile temp("t_partial.txt");
    temp.write("helloworld\n"
               "hello world\n");

    ProcessFileResult res = process_file(temp.path, "hello ");

    REQUIRE_FALSE(res.error.has_value());
    REQUIRE(res.matched_lines.has_value());
    REQUIRE(res.matched_lines->size() == 1);
    REQUIRE(res.total_matches == 1);

    REQUIRE((*res.matched_lines)[0].first == 2);
    REQUIRE((*res.matched_lines)[0].second == "hello world");
}

TEST_CASE("process_file: multiple matches in one line")
{
    TempFile temp("t2.txt");
    temp.write("hello world; hello world; hello world;\n");

    ProcessFileResult res = process_file(temp.path, "hello");

    REQUIRE_FALSE(res.error.has_value());
    REQUIRE(res.matched_lines.has_value());
    REQUIRE(res.matched_lines->size() == 1);
    REQUIRE(res.total_matches == 3);
    REQUIRE((*res.matched_lines)[0].first == 1);
    REQUIRE((*res.matched_lines)[0].second == "hello world; hello world; hello world;");
}

TEST_CASE("process_file: multiple matches in multiple lines")
{
    TempFile temp("t3.txt");
    temp.write("first hello world\n"
               "no world\n"
               "second hello world\n");

    ProcessFileResult res = process_file(temp.path, "hello");

    REQUIRE_FALSE(res.error.has_value());
    REQUIRE(res.matched_lines.has_value());
    REQUIRE(res.matched_lines->size() == 2);
    REQUIRE(res.total_matches == 2);


    REQUIRE((*res.matched_lines)[0].first == 1);
    REQUIRE((*res.matched_lines)[0].second == "first hello world");

    REQUIRE((*res.matched_lines)[1].first == 3);
    REQUIRE((*res.matched_lines)[1].second == "second hello world");
}

TEST_CASE("process_file: multiple matches in every line")
{
    TempFile temp("t3.txt");
    temp.write("first hello world; second hello world; third hello world;\n"
               "fourth hello world; fifth hello world\n"
               "sixs hello world; seventh hello world; eights hello world; ninth hello world;\n");

    ProcessFileResult res = process_file(temp.path, "hello");

    REQUIRE_FALSE(res.error.has_value());
    REQUIRE(res.matched_lines.has_value());
    REQUIRE(res.matched_lines->size() == 3);
    REQUIRE(res.total_matches == 9);


    REQUIRE((*res.matched_lines)[0].first == 1);
    REQUIRE((*res.matched_lines)[0].second == "first hello world; second hello world; third hello world;");

    REQUIRE((*res.matched_lines)[1].first == 2);
    REQUIRE((*res.matched_lines)[1].second == "fourth hello world; fifth hello world");

    REQUIRE((*res.matched_lines)[2].first == 3);
    REQUIRE((*res.matched_lines)[2].second == "sixs hello world; seventh hello world; eights hello world; ninth hello world;");
}

TEST_CASE("process_file: pattern contains special characters")
{
    TempFile temp("t_special.txt");
    temp.write("a.c\n"
               "a*c\n"
               "a[c]\n");

    ProcessFileResult res = process_file(temp.path, "a*c");

    REQUIRE_FALSE(res.error.has_value());
    REQUIRE(res.matched_lines.has_value());
    REQUIRE(res.matched_lines->size() == 1);
    REQUIRE((*res.matched_lines)[0].second == "a*c");
}

TEST_CASE("process_file: no matches")
{
    TempFile temp("t4.txt");
    temp.write("aaa\nbbb\nccc\n");

    ProcessFileResult res = process_file(temp.path, "hello");

    REQUIRE_FALSE(res.error.has_value());
    REQUIRE(res.matched_lines.has_value());
    REQUIRE(res.matched_lines->empty());
}

TEST_CASE("process_file: empty file")
{
    TempFile temp("t5.txt");
    temp.write("");

    ProcessFileResult res = process_file(temp.path, "hello");

    REQUIRE_FALSE(res.error.has_value());
    REQUIRE(res.matched_lines.has_value());
    REQUIRE(res.matched_lines->empty());
}

TEST_CASE("process_file: missing file")
{
    ProcessFileResult res = process_file("no_such_file_123.txt", "hello");

    REQUIRE_FALSE(res.matched_lines.has_value());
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
#endif

    ProcessFileResult res = process_file(file_path, "secret");

#ifdef __linux__
    REQUIRE_FALSE(res.matched_lines.has_value());
    REQUIRE(res.error.has_value());
#else
    // On Windows perms don't behave reliably
    if (res.matched_lines.has_value()) REQUIRE(res.matched_lines->empty());
#endif

#ifdef __linux__
    fs::permissions(file_path, fs::perms::owner_all, fs::perm_options::replace);
#endif
}
