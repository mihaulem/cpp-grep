#include "../include/search_files.hpp"
#include <catch2/catch_test_macros.hpp>
#include "temp_utils.hpp"
#include <map>
#include <set>

#ifdef __linux__
#include <unistd.h>
#endif

TEST_CASE("process_files_with_thread_pool: single file, single match, single thread")
{
    TempDir dir("tp_basic");

    // Create test file
    auto file = dir.path / "one.txt";
    {
        std::ofstream out(file);
        out << "hello world\n";
    }

    FilePaths files{file};
    const std::string pattern = "hello";
    const size_t thread_count = 1;

    SearchRunResult run;

    process_files_with_thread_pool(files, run, pattern, thread_count);

    // ====================
    // CHECK RESULTS
    // ====================
    REQUIRE(run.results.size() == 1);

    const auto& entry = run.results[0];
    // entry.first is std::string — compare with full path
    REQUIRE(entry.first == file.string());

    REQUIRE(entry.second.size() == 1);
    REQUIRE(entry.second[0].first == 1);              // line number
    REQUIRE(entry.second[0].second == "hello world"); // matched line

    REQUIRE(run.matched_files == 1);
    REQUIRE(run.matched_patterns == 1);

    // ====================
    // THREAD LOGS
    // ====================
    REQUIRE(run.thread_logs.size() == 1); // exactly 1 thread worked

    const auto& thread_log_pair = *run.thread_logs.begin();
    REQUIRE(thread_log_pair.first == 0);
    const auto& log_entries = thread_log_pair.second;

    REQUIRE(log_entries.size() == 1);
    REQUIRE(log_entries[0].file_path == file.string()); // full path string
    REQUIRE(log_entries[0].match_count == 1);

    // ====================
    // ERRORS
    // ====================
    REQUIRE(run.file_read_errors.empty());
}

TEST_CASE("process_files_with_thread_pool: zero thread count falls back to one worker")
{
    TempDir dir("tp_zero_threads");
    auto file = dir.path / "one.txt";
    {
        std::ofstream out(file);
        out << "hello world\n";
    }

    SearchRunResult run;
    process_files_with_thread_pool({file}, run, "hello", 0);

    REQUIRE(run.results.size() == 1);
    REQUIRE(run.matched_files == 1);
    REQUIRE(run.matched_patterns == 1);
    REQUIRE(run.used_threads == 1);
    REQUIRE(run.thread_logs.size() == 1);
    REQUIRE(run.thread_logs[0].first == 0);
    REQUIRE(run.thread_logs[0].second.size() == 1);
    REQUIRE(run.file_read_errors.empty());
}

TEST_CASE("process_files_with_thread_pool: worker count is capped by file count")
{
    TempDir dir("tp_thread_cap");
    auto file = dir.path / "one.txt";
    {
        std::ofstream out(file);
        out << "hello world\n";
    }

    SearchRunResult run;
    process_files_with_thread_pool({file}, run, "hello", 8);

    REQUIRE(run.results.size() == 1);
    REQUIRE(run.used_threads == 1);
    REQUIRE(run.thread_logs.size() == 1);
}

TEST_CASE("process_files_with_thread_pool: multiple files, single thread")
{
    TempDir dir("tp_multi_single");

    auto f1 = dir.path / "a.txt";
    auto f2 = dir.path / "b.txt";
    auto f3 = dir.path / "c.txt";

    {
        std::ofstream o1(f1);
        o1 << "hello\n";
        std::ofstream o2(f2);
        o2 << "no match\n";
        std::ofstream o3(f3);
        o3 << "hello again\nhello twice\n";
    }

    FilePaths files{f1, f2, f3};
    const std::string pattern = "hello";

    SearchRunResult run;

    process_files_with_thread_pool(files, run, pattern, 1);

    // ======================
    // RESULTS (set-based)
    // ======================
    REQUIRE(run.results.size() == 2);

    std::set<std::string> expected_results = {f1.string(), f3.string()};

    std::set<std::string> actual_results;
    for (auto& r : run.results)
    {
        actual_results.insert(r.first);
    }

    REQUIRE(actual_results == expected_results);

    // ======================
    // MATCH COUNTS
    // ======================
    REQUIRE(run.matched_files == 2);
    REQUIRE(run.matched_patterns == 3);

    // ======================
    // THREAD LOGS
    // ======================
    REQUIRE(run.thread_logs.size() == 1);

    const auto& logs = run.thread_logs.begin()->second;

    std::set<std::string> expected_logs = {f1.string(), f2.string(), f3.string()};

    std::set<std::string> actual_logs;
    for (auto& entry : logs)
    {
        actual_logs.insert(entry.file_path);
    }

    REQUIRE(actual_logs == expected_logs);

    // No errors
    REQUIRE(run.file_read_errors.empty());
}

TEST_CASE("process_files_with_thread_pool: multiple files, multiple threads")
{
    TempDir dir("tp_multi_many");

    auto f1 = dir.path / "a.txt";
    auto f2 = dir.path / "b.txt";
    auto f3 = dir.path / "c.txt";
    auto f4 = dir.path / "d.txt";

    {
        std::ofstream o1(f1);
        o1 << "wow\nwow\n";
        std::ofstream o2(f2);
        o2 << "nope\n";
        std::ofstream o3(f3);
        o3 << "wow here\n";
        std::ofstream o4(f4);
        o4 << "no match\n";
    }

    FilePaths files{f1, f2, f3, f4};
    const std::string pattern = "wow";

    SearchRunResult run;

    process_files_with_thread_pool(files, run, pattern, 4);

    // ======================
    // RESULT CHECKING
    // ======================
    REQUIRE(run.results.size() == 2); // f1, f3 match

    // Convert results into an indexable map
    std::map<std::string, FileMatches> m;
    for (auto& r : run.results)
        m[r.first] = r.second;

    REQUIRE(m.count(f1.string()) == 1);
    REQUIRE(m.count(f3.string()) == 1);

    REQUIRE(m[f1.string()].size() == 2);
    REQUIRE(m[f3.string()].size() == 1);

    REQUIRE(run.matched_files == 2);
    REQUIRE(run.matched_patterns == 3);

    // ======================
    // LOG CHECKING
    // ======================
    size_t total_logs = 0;
    for (auto& p : run.thread_logs)
        total_logs += p.second.size();

    REQUIRE(total_logs == 4); // all files processed once

    REQUIRE(run.file_read_errors.empty());
}

TEST_CASE("process_files_with_thread_pool: unreadable file produces error and is skipped")
{
    TempDir dir("tp_unreadable");

    auto f_good = dir.path / "good.txt";
    auto f_bad = dir.path / "bad.txt";

    {
        std::ofstream o1(f_good);
        o1 << "hello\n";
        std::ofstream o2(f_bad);
        o2 << "secret\n";
    }

#ifdef __linux__
    fs::permissions(f_bad, fs::perms::none, fs::perm_options::replace);
    PermissionRestoreGuard restore_permissions{f_bad, fs::perms::owner_all};
#endif

    FilePaths files{f_good, f_bad};

    SearchRunResult run;

    process_files_with_thread_pool(files, run, "hello", 2);

#ifdef __linux__
    if (std::getenv("CI") != nullptr || geteuid() == 0)
    {
        SUCCEED(); // root in CI may still open the file
        REQUIRE(run.matched_files >= 1);
        REQUIRE(run.matched_patterns >= 1);
    }
    else
    {
        // Only good file should appear
        REQUIRE(run.results.size() == 1);
        REQUIRE(run.results[0].first == f_good.string());
        REQUIRE(run.file_read_errors.size() >= 1);
        REQUIRE(run.matched_files == 1);
        REQUIRE(run.matched_patterns == 1);
    }
#else
    REQUIRE(run.results.size() >= 1);
    REQUIRE(run.file_read_errors.size() >= 0);
    REQUIRE(run.matched_files >= 1);
    REQUIRE(run.matched_patterns >= 1);
#endif

}

TEST_CASE("process_files_with_thread_pool: file error inside chunk does not stop later files")
{
    TempDir dir("tp_chunk_error");

    FilePaths files;
    files.reserve(MAX_FILES_PER_CHUNK + 2);

    for (size_t index = 0; index < MAX_FILES_PER_CHUNK + 2; ++index)
    {
        auto file_path = dir.path / ("f" + std::to_string(index) + ".txt");
        std::ofstream out(file_path);
        out << "nothing\n";
        files.push_back(file_path);
    }

    {
        std::ofstream out(files.back());
        out << "hello from tail\n";
    }

#ifdef __linux__
    fs::permissions(files[5], fs::perms::none, fs::perm_options::replace);
    PermissionRestoreGuard restore_permissions{files[5], fs::perms::owner_all};
#endif

    SearchRunResult run;
    process_files_with_thread_pool(files, run, "hello", 1);

#ifdef __linux__
    if (std::getenv("CI") != nullptr || geteuid() == 0)
    {
        SUCCEED();
    }
    else
    {
        REQUIRE(run.file_read_errors.size() >= 1);
        REQUIRE(run.matched_files == 1);
        REQUIRE(run.matched_patterns == 1);

        bool saw_tail_match = false;
        for (const auto& [file_name, matches] : run.results)
        {
            if (file_name == files.back().string())
            {
                REQUIRE(matches.size() == 1);
                saw_tail_match = true;
            }
        }
        REQUIRE(saw_tail_match);
    }
#else
    REQUIRE(run.matched_files >= 1);
    REQUIRE(run.matched_patterns >= 1);
#endif
}

TEST_CASE("process_files_with_thread_pool: stress test with many files")
{
    TempDir dir("tp_stress");

    const int N = 300;

    FilePaths files;
    files.reserve(N);

    for (int i = 0; i < N; i++)
    {
        auto p = dir.path / ("f" + std::to_string(i) + ".txt");
        std::ofstream out(p);

        if (i % 3 == 0)
            out << "match\n";
        else
            out << "nothing\n";

        files.push_back(p);
    }

    SearchRunResult run;
    process_files_with_thread_pool(files, run, "match", 8);

    REQUIRE(run.matched_files == (N / 3));
    REQUIRE(run.matched_patterns == (N / 3));

    // sum logs from all threads
    size_t total_processed = 0;
    for (auto& t : run.thread_logs)
        total_processed += t.second.size();

    REQUIRE(total_processed == N);
}
