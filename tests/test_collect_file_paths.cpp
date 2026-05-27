#include "../include/search_files.hpp"
#include <catch2/catch_test_macros.hpp>
#include "temp_utils.hpp"

#ifdef __linux__
#include <unistd.h>
#endif

TEST_CASE("collect_file_paths: basic directory is scanned correctly")
{
    TempDir dir("collect_basic");
    dir.create_file("a.txt", "aaa");
    dir.create_file("b.txt", "bbb");

    auto result = collect_file_paths(dir.path);

    REQUIRE(result.files.size() == 2);
    REQUIRE(result.scan_errors.empty());
}

TEST_CASE("collect_file_paths: iteration failure produces error entry")
{
#ifdef __linux__
    TempDir root("collect_iter_fail");

    auto sub = root.create_subdir("locked");
    sub.create_file("x.txt", "secret");

    fs::permissions(sub.path, fs::perms::owner_exec, fs::perm_options::replace);
    PermissionRestoreGuard restore_permissions{sub.path, fs::perms::owner_all};

    auto result = collect_file_paths(root.path);

    if (std::getenv("CI") != nullptr || geteuid() == 0)
    {
        SUCCEED(); // root in CI does not produce scan errors
    }
    else
    {
        REQUIRE(result.scan_errors.size());
        bool has_iteration = false;
        for (auto& err : result.scan_errors)
        {
            if (err.code == scan_err::iteration_failure) 
            {
                has_iteration = true;
                break;
            }
        }

        REQUIRE(has_iteration == true);
    }
#endif
}
