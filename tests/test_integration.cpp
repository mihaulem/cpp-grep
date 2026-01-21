#include <catch2/catch_test_macros.hpp>
#include "../include/search_files.hpp"
#include "../include/output_data.hpp"
#include "../include/read_parameters.hpp"
#include "temp_utils.hpp"

TEST_CASE("Full pipeline: scan → process → write → read")
{
    TempDir dir("integration_test");

    dir.create_file("a.txt", "hello\nworld\nhello again\n");
    dir.create_file("b.txt", "nothing here\n");
    dir.create_file("c.txt", "hello once more\n");

    // 1. Collect files
    FsScanResult scan = collect_file_paths(dir.path);
    REQUIRE(scan.files.size() == 3);
    REQUIRE(scan.scan_errors.empty());

    // 2. Process files with thread pool
    SearchRunResult run;
    process_files_with_thread_pool(
        scan.files,
        run,
        "hello",
        4
    );

    REQUIRE(run.matched_files == 2);
    REQUIRE(run.matched_patterns == 3);

    // 3. Write result file
    TempFile result_file("integration_result.txt");
    {
        std::ofstream out(result_file.path);
        write_data_to_result_file(out, run.results);
    }

    // 4. Read back result file and check contents
    std::ifstream in(result_file.path);
    REQUIRE(in.is_open());

    std::istreambuf_iterator<char> it_begin(in);
    std::istreambuf_iterator<char> it_end;
    std::string output(it_begin, it_end);


    REQUIRE(output.find("In file:") != std::string::npos);
    REQUIRE(output.find("Line") != std::string::npos);
    REQUIRE(output.find("hello") != std::string::npos);
}
