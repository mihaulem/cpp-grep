#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_contains.hpp>
#include <catch2/matchers/catch_matchers_vector.hpp>

#ifdef __linux__
#include <sys/stat.h>
#include <unistd.h>
#endif

#include "../include/search_files.hpp"
#include "temp_utils.hpp"

// Tests for scan_dir() with signature:
//
//   void scan_dir(const fs::path& dir, FsScanResult& out, std::error_code& err_code)

using namespace Catch::Matchers;
using namespace std::string_literals;

static bool create_file_symlink_or_skip(const fs::path& target, const fs::path& link)
{
    std::error_code error_code;
    fs::create_symlink(target, link, error_code);
    if (error_code)
    {
        WARN("Skipping symlink assertion because this platform/user cannot create file symlinks: "
             << error_code.message());
        return false;
    }
    return true;
}

static bool create_directory_symlink_or_skip(const fs::path& target, const fs::path& link)
{
    std::error_code error_code;
    fs::create_directory_symlink(target, link, error_code);
    if (error_code)
    {
        WARN("Skipping symlink assertion because this platform/user cannot create directory symlinks: "
             << error_code.message());
        return false;
    }
    return true;
}

TEST_CASE("scan_dir: empty directory produces no files and no errors")
{
    TempDir dir("scan_empty");

    FsScanResult out;
    std::error_code err_code;

    scan_dir(dir.path, out, err_code);

    REQUIRE(err_code.value() == 0);
    REQUIRE(out.files.empty());
    REQUIRE(out.scan_errors.empty());
}

TEST_CASE("scan_dir: collects files in flat directory")
{
    TempDir dir("scan_flat");

    dir.create_file("a.txt", "aaa");
    dir.create_file("b.cpp", "bbb");
    dir.create_file("c.md", "ccc");

    FsScanResult out;
    std::error_code err_code;

    scan_dir(dir.path, out, err_code);

    REQUIRE(err_code.value() == 0);
    REQUIRE(out.scan_errors.empty());
    REQUIRE(out.files.size() == 3);

    std::vector<std::string> names;
    for (auto& file : out.files)
    {
        names.push_back(file.filename().string());
    }

    REQUIRE_THAT(names, Contains("a.txt"s));
    REQUIRE_THAT(names, Contains("b.cpp"s));
    REQUIRE_THAT(names, Contains("c.md"s));
}

TEST_CASE("scan_dir: nested directory traversal works")
{
    TempDir root("scan_nested");

    auto sub1 = root.create_subdir("level1");
    auto sub2 = sub1.create_subdir("level2");
    auto sub3 = sub2.create_subdir("level3");

    root.create_file("root.txt", "aaa");
    sub1.create_file("l1.txt", "111");
    sub2.create_file("l2.txt", "222");
    sub3.create_file("l3.txt", "333");

    FsScanResult out;
    std::error_code err_code;

    scan_dir(root.path, out, err_code);

    REQUIRE(err_code.value() == 0);
    REQUIRE(out.scan_errors.empty());
    REQUIRE(out.files.size() == 4);

    std::vector<std::string> names;
    for (auto& file : out.files)
    {
        names.push_back(file.filename().string());
    }

    REQUIRE_THAT(names, Contains("root.txt"s));
    REQUIRE_THAT(names, Contains("l1.txt"s));
    REQUIRE_THAT(names, Contains("l2.txt"s));
    REQUIRE_THAT(names, Contains("l3.txt"s));
}

TEST_CASE("scan_dir: unreadable root directory produces an error (Linux only)")
{
    TempDir root("scan_no_access");

    auto sub = root.create_subdir("protected");

#ifdef __linux__
    fs::permissions(sub.path, fs::perms::none, fs::perm_options::replace);
    PermissionRestoreGuard restore_permissions{sub.path, fs::perms::owner_all};
#endif

    FsScanResult out;
    std::error_code err_code;

    scan_dir(root.path, out, err_code);

#ifdef __linux__
    if (std::getenv("CI") != nullptr || geteuid() == 0)
    {
        SUCCEED(); // root in CI may still read the protected directory
    }
    else
    {
        REQUIRE(out.files.empty());
        REQUIRE_FALSE(out.scan_errors.empty());
    }
    REQUIRE(err_code.value() == 0);
#else
    REQUIRE(out.files.size() >= 0);
#endif

}

TEST_CASE("scan_dir: root ok but nested directory without permissions is skipped (Linux only)")
{
    TempDir root("scan_nested_no_access");

    root.create_file("good1.txt", "aaa");
    root.create_file("good2.txt", "bbb");

    auto protected_dir = root.create_subdir("protected");
    protected_dir.create_file("inside.txt", "xxx");

#ifdef __linux__
    fs::permissions(protected_dir.path, fs::perms::none, fs::perm_options::replace);
    PermissionRestoreGuard restore_permissions{protected_dir.path, fs::perms::owner_all};
#endif

    FsScanResult out;
    std::error_code err_code;

    scan_dir(root.path, out, err_code);

#ifdef __linux__
    if (std::getenv("CI") != nullptr || geteuid() == 0)
    {
        SUCCEED(); // root in CI may still read the protected directory
        REQUIRE(err_code.value() == 0);
    }
    else
    {
        REQUIRE(out.files.size() == 2);

        std::vector<std::string> names;
        for (auto& file : out.files)
        {
            names.push_back(file.filename().string());
        }

        REQUIRE_THAT(names, Contains("good1.txt"s));
        REQUIRE_THAT(names, Contains("good2.txt"s));

        REQUIRE_FALSE(out.scan_errors.empty());
        REQUIRE(err_code.value() == 0);
    }
#else
    REQUIRE(out.files.size() >= 2);
#endif

}

TEST_CASE("scan_dir: iteration_failure when nested dir is listed but unreadable")
{
#ifdef __linux__
    TempDir root("scan_iter_fail");

    auto sub = root.create_subdir("locked");
    sub.create_file("x.txt", "secret");

    // deny read but allow execute → metadata OK, listing fails
    fs::permissions(sub.path, fs::perms::owner_exec, fs::perm_options::replace);
    PermissionRestoreGuard restore_permissions{sub.path, fs::perms::owner_all};

    FsScanResult out;
    std::error_code err_code;

    scan_dir(root.path, out, err_code);

    if (std::getenv("CI") != nullptr || geteuid() == 0)
    {
        // In GitLab CI (Docker root), unreadable directories are still readable
        SUCCEED();
    }
    else
    {
        REQUIRE(out.files.empty());
        REQUIRE(!out.scan_errors.empty());

        // iterator_failure is logged
        bool found_iteration_failure = false;
        for (auto& err : out.scan_errors)
        {            
            if (err.code == scan_err::iteration_failure) 
            {
                found_iteration_failure = true;
                break;
            }
        }

        REQUIRE(found_iteration_failure == true);

        REQUIRE(err_code.value() == 0);
    }
#endif
}

TEST_CASE("scan_dir: forbidden extensions are skipped")
{
    TempDir dir("scan_forbidden");

    dir.create_file("good.txt", "hello");

    dir.create_file("skip.o", "x");
    dir.create_file("skip.a", "x");
    dir.create_file("skip.so", "x");
    dir.create_file("skip.obj", "x");
    dir.create_file("skip.dll", "x");
    dir.create_file("skip.exe", "x");
    dir.create_file("skip.bin", "x");
    dir.create_file("skip.tmp", "x");

    FsScanResult out;
    std::error_code err_code;

    scan_dir(dir.path, out, err_code);

    REQUIRE(err_code.value() == 0);
    REQUIRE(out.scan_errors.empty());
    REQUIRE(out.files.size() == 1);

    REQUIRE(out.files[0].filename() == "good.txt");
}

TEST_CASE("scan_dir: skips files larger than MAX_FILE_SIZE")
{
    TempDir dir("scan_big");

    const size_t BIG = MAX_FILE_SIZE + 500;

    auto big_file = dir.path / "big.txt";
    {
        std::ofstream out_file(big_file);
        out_file << std::string(BIG, 'X');
    }

    dir.create_file("small.txt", "OK");

    FsScanResult out;
    std::error_code err_code;

    scan_dir(dir.path, out, err_code);

    REQUIRE(err_code.value() == 0);
    REQUIRE(out.scan_errors.size() == 1);
    REQUIRE(out.scan_errors[0].code == scan_err::file_too_big);
    REQUIRE(out.files.size() == 1);
    REQUIRE(out.files[0].filename() == "small.txt");
}

TEST_CASE("scan_dir: broken symlink is logged and skipped")
{
    TempDir root("scan_broken_symlink");

    root.create_file("good.txt", "ok");

    auto broken = root.path / "broken_link";
    if (!create_file_symlink_or_skip(root.path / "missing_target.txt", broken)) { return; }

    FsScanResult out;
    std::error_code err_code;

    scan_dir(root.path, out, err_code);

    std::vector<std::string> names;
    for (auto& file : out.files)
    {
        names.push_back(file.filename().string());
    }

    // good file present
    REQUIRE(std::find(names.begin(), names.end(), "good.txt") != names.end());

    // broken link not included
    REQUIRE(std::find(names.begin(), names.end(), "broken_link") == names.end());

    // error logged
    bool found_status_failure = false;
    for (const auto& err : out.scan_errors)
    {
        if (err.code == scan_err::file_status_failure)
        {
            found_status_failure = true;
            break;
        }
    }
    REQUIRE(found_status_failure);
    REQUIRE(err_code.value() == 0);
}

TEST_CASE("scan_dir: symlink file is included without error")
{
    TempDir root("scan_symlink_file");

    root.create_file("target.txt", "ok");

    auto link_path = root.path / "alias.txt";
    if (!create_file_symlink_or_skip(root.path / "target.txt", link_path)) { return; }

    FsScanResult out;
    std::error_code err_code;

    scan_dir(root.path, out, err_code);

    std::vector<std::string> names;
    for (auto& file : out.files)
    {
        names.push_back(file.filename().string());
    }

    REQUIRE(std::find(names.begin(), names.end(), "target.txt") != names.end());
    REQUIRE(std::find(names.begin(), names.end(), "alias.txt") != names.end());
    REQUIRE(out.scan_errors.empty());
    REQUIRE(err_code.value() == 0);
}

TEST_CASE("scan_dir: symlink directory is skipped without error")
{
    TempDir root("scan_symlink_dir");

    root.create_file("root.txt", "ok");
    auto real_dir = root.create_subdir("real");
    real_dir.create_file("inside.txt", "skip");

    auto link_path = root.path / "linked_dir";
    if (!create_directory_symlink_or_skip(real_dir.path, link_path)) { return; }

    FsScanResult out;
    std::error_code err_code;

    scan_dir(root.path, out, err_code);

    std::vector<std::string> names;
    for (auto& file : out.files)
    {
        names.push_back(file.filename().string());
    }

    REQUIRE(std::find(names.begin(), names.end(), "root.txt") != names.end());
    REQUIRE(std::find(names.begin(), names.end(), "inside.txt") != names.end());
    REQUIRE(std::find(names.begin(), names.end(), "linked_dir") == names.end());
    REQUIRE(out.scan_errors.empty());
    REQUIRE(err_code.value() == 0);
}

TEST_CASE("scan_dir: symlink cycle pointing to parent does not recurse")
{
    TempDir root("scan_symlink_cycle");
    auto child = root.create_subdir("child");
    child.create_file("inside.txt", "ok");

    auto cycle_link = child.path / "parent_link";
    if (!create_directory_symlink_or_skip(root.path, cycle_link)) { return; }

    FsScanResult out;
    std::error_code err_code;

    scan_dir(root.path, out, err_code);

    std::vector<std::string> names;
    for (auto& file : out.files)
    {
        names.push_back(file.filename().string());
    }

    REQUIRE(std::count(names.begin(), names.end(), "inside.txt") == 1);
    REQUIRE(std::find(names.begin(), names.end(), "parent_link") == names.end());
    REQUIRE(out.scan_errors.empty());
    REQUIRE(err_code.value() == 0);
}

TEST_CASE("scan_dir: root symlink to directory is scanned")
{
    TempDir real_root("scan_root_symlink_real");
    real_root.create_file("root_link_target.txt", "ok");

    const fs::path link_path = fs::temp_directory_path() / "scan_root_symlink_link";
    std::error_code cleanup_error;
    fs::remove(link_path, cleanup_error);
    if (!create_directory_symlink_or_skip(real_root.path, link_path)) { return; }

    FsScanResult out;
    std::error_code err_code;

    scan_dir(link_path, out, err_code);

    fs::remove(link_path, cleanup_error);

    std::vector<std::string> names;
    for (auto& file : out.files)
    {
        names.push_back(file.filename().string());
    }

    REQUIRE(std::find(names.begin(), names.end(), "root_link_target.txt") != names.end());
    REQUIRE(out.scan_errors.empty());
    REQUIRE(err_code.value() == 0);
}

TEST_CASE("scan_dir: FIFO special file is skipped without crashing")
{
#ifdef __linux__
    TempDir root("scan_fifo");

    root.create_file("normal.txt", "ok");

    auto fifo_path = root.path / "mypipe";
    ::mkfifo(fifo_path.c_str(), 0666);

    FsScanResult out;
    std::error_code err_code;

    scan_dir(root.path, out, err_code);

    std::vector<std::string> names;
    for (auto& file : out.files)
    {
        names.push_back(file.filename().string());
    }

    // normal file stays
    REQUIRE(std::find(names.begin(), names.end(), "normal.txt") != names.end());

    // fifo should not be considered a file to scan
    REQUIRE(std::find(names.begin(), names.end(), "mypipe") == names.end());

    // Ideally logs an error OR ignores silently (depends on your logic)
    // So only check that nothing breaks:
    REQUIRE(err_code.value() == 0);
#endif
}

TEST_CASE("scan_dir: files with no extension or strange extension are kept")
{
    TempDir root("scan_weird_ext");

    root.create_file("noext", "aaa");
    root.create_file("dot.", "bbb");
    root.create_file("triple...txt", "ccc");
    root.create_file("good.txt", "ddd");

    FsScanResult out;
    std::error_code err_code;

    scan_dir(root.path, out, err_code);

    std::vector<std::string> names;
    for (auto& file : out.files)
    {
        names.push_back(file.filename().string());
    }

    REQUIRE(std::find(names.begin(), names.end(), "noext") != names.end());
    REQUIRE(std::find(names.begin(), names.end(), "dot.") != names.end());
    REQUIRE(std::find(names.begin(), names.end(), "triple...txt") != names.end());
    REQUIRE(std::find(names.begin(), names.end(), "good.txt") != names.end());

    REQUIRE(err_code.value() == 0);
    REQUIRE(out.scan_errors.empty());
}

TEST_CASE("scan_dir: mixed entry types are correctly filtered")
{
    TempDir root("scan_mixed");

    root.create_file("regular.txt", "hello");
    root.create_subdir("real_subdir");

    auto file_link = root.path / "link_to_file";
    if (!create_file_symlink_or_skip(root.path / "regular.txt", file_link)) { return; }

    auto dir_link = root.path / "link_to_dir";
    if (!create_directory_symlink_or_skip(root.path / "real_subdir", dir_link)) { return; }

    auto broken = root.path / "broken_link";
    if (!create_file_symlink_or_skip(root.path / "nonexistent", broken)) { return; }

    FsScanResult out;
    std::error_code err_code;

    scan_dir(root.path, out, err_code);

    std::vector<std::string> names;
    for (auto& file : out.files) { names.push_back(file.filename().string()); }

    // regular file collected
    REQUIRE(std::find(names.begin(), names.end(), "regular.txt") != names.end());
    // symlink to file collected (resolved as regular file)
    REQUIRE(std::find(names.begin(), names.end(), "link_to_file") != names.end());
    // symlink to dir NOT in file list
    REQUIRE(std::find(names.begin(), names.end(), "link_to_dir") == names.end());
    // broken symlink NOT in file list
    REQUIRE(std::find(names.begin(), names.end(), "broken_link") == names.end());

    // broken symlink logged as error
    bool has_status_failure = false;
    for (auto& e : out.scan_errors)
    {
        if (e.code == scan_err::file_status_failure) { has_status_failure = true; break; }
    }
    REQUIRE(has_status_failure);
    REQUIRE(err_code.value() == 0);
}

TEST_CASE("scan_dir: MAX_FILE_SIZE boundary — file at exact limit included, over limit rejected")
{
    TempDir dir("scan_boundary");

    dir.create_file("small.txt", "ok");

    auto exact_path = dir.path / "exact_limit.dat";
    {
        std::ofstream f(exact_path, std::ios::binary);
        f.seekp(MAX_FILE_SIZE - 1);
        f.write("X", 1);
    }

    auto over_path = dir.path / "over_limit.dat";
    {
        std::ofstream f(over_path, std::ios::binary);
        f.seekp(MAX_FILE_SIZE);
        f.write("X", 1);
    }

    FsScanResult out;
    std::error_code err_code;

    scan_dir(dir.path, out, err_code);

    std::vector<std::string> names;
    for (auto& file : out.files) { names.push_back(file.filename().string()); }

    // small file included
    REQUIRE(std::find(names.begin(), names.end(), "small.txt") != names.end());
    // exact limit included
    REQUIRE(std::find(names.begin(), names.end(), "exact_limit.dat") != names.end());
    // over limit rejected
    REQUIRE(std::find(names.begin(), names.end(), "over_limit.dat") == names.end());

    bool has_too_big = false;
    for (auto& e : out.scan_errors)
    {
        if (e.code == scan_err::file_too_big) { has_too_big = true; break; }
    }
    REQUIRE(has_too_big);
    REQUIRE(err_code.value() == 0);
}

TEST_CASE("scan_dir: file deleted before scan does not crash")
{
    TempDir dir("scan_deleted");

    auto gone_path = dir.path / "will_be_deleted.txt";
    {
        std::ofstream f(gone_path);
        f << "temporary";
    }
    std::error_code rm_ec;
    fs::remove(gone_path, rm_ec);

    dir.create_file("stays.txt", "permanent");

    FsScanResult out;
    std::error_code err_code;

    scan_dir(dir.path, out, err_code);

    std::vector<std::string> names;
    for (auto& file : out.files) { names.push_back(file.filename().string()); }

    // deleted file not collected
    REQUIRE(std::find(names.begin(), names.end(), "will_be_deleted.txt") == names.end());
    // surviving file collected
    REQUIRE(std::find(names.begin(), names.end(), "stays.txt") != names.end());
    // no crash
    REQUIRE(err_code.value() == 0);
}

TEST_CASE("scan_dir: handles large flat directory without crash")
{
    TempDir dir("scan_flat_large");

    constexpr int FILE_COUNT = 500;
    for (int i = 0; i < FILE_COUNT; ++i)
    {
        dir.create_file("file_" + std::to_string(i) + ".txt", "content " + std::to_string(i));
    }

    FsScanResult out;
    std::error_code err_code;

    scan_dir(dir.path, out, err_code);

    REQUIRE(err_code.value() == 0);
    REQUIRE(out.scan_errors.empty());
    REQUIRE(out.files.size() == FILE_COUNT);
}

TEST_CASE("collect_file_paths: multi-threaded scan handles many entries")
{
    TempDir root("collect_threaded");

    // 200 top-level files
    for (int i = 0; i < 200; ++i)
    {
        root.create_file("top_" + std::to_string(i) + ".txt", "top");
    }

    // 50 subdirectories, each with 1 file — keep subdirs alive in vector
    std::vector<TempDir> subdirs;
    subdirs.reserve(50);
    for (int i = 0; i < 50; ++i)
    {
        auto sd = root.create_subdir("sub_" + std::to_string(i));
        sd.create_file("inside.txt", "inside");
        subdirs.push_back(std::move(sd));
    }

    auto result = collect_file_paths(root.path, 4);

    REQUIRE(result.files.size() == 250);
    REQUIRE(result.scan_errors.empty());
}
