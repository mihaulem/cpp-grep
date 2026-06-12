#pragma once
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <utility>

namespace fs = std::filesystem;

// RAII wrapper for temporary directories used in tests
struct TempDir
{
    std::filesystem::path path;

private:
    struct ExistingPathTag
    {
    };

    TempDir(std::filesystem::path existing_path, ExistingPathTag tag) : path(std::move(existing_path)) {}

    static auto make_unique_path(const std::string& prefix) -> std::filesystem::path
    {
        static std::atomic_uint64_t counter{0};

        const auto suffix = std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + "-" +
                            std::to_string(counter.fetch_add(1, std::memory_order_relaxed));
        return std::filesystem::temp_directory_path() / (prefix + "-" + suffix);
    }

    static void create_directory_or_throw(const std::filesystem::path& dir_path)
    {
        std::error_code err_code;
        if (!std::filesystem::create_directory(dir_path, err_code))
        {
            const auto error_message = err_code ? err_code.message() : "path already exists";
            throw std::runtime_error("Failed to create temp directory: " + dir_path.string() + " : " + error_message);
        }
    }

public:
    explicit TempDir(const std::string& dirname) : path(make_unique_path(dirname))
    {
        create_directory_or_throw(path);
    }

    ~TempDir()
    {
        std::error_code err_code;
        if (!path.empty()) { std::filesystem::remove_all(path, err_code); }
    }

    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;
    TempDir(TempDir&& other) noexcept : path(std::exchange(other.path, {})) {}
    auto operator=(TempDir&& other) noexcept -> TempDir&
    {
        if (this != &other)
        {
            std::error_code err_code;
            if (!path.empty()) { std::filesystem::remove_all(path, err_code); }
            path = std::exchange(other.path, {});
        }
        return *this;
    }

    // NOLINT(bugprone-easily-swappable-parameters)
    std::string create_file(const std::string& name, const std::string& content) const
    {
        auto file_path = (path / name).string();
        std::ofstream out(file_path);
        out << content;
        return file_path;
    }

    TempDir create_subdir(const std::string& name) const
    {
        fs::path new_path = path / name;
        create_directory_or_throw(new_path);

        return TempDir(std::move(new_path), ExistingPathTag{});
    }
};

struct PermissionRestoreGuard
{
    fs::path path;
    fs::perms perms;

    PermissionRestoreGuard(fs::path restore_path, fs::perms restore_perms)
        : path(std::move(restore_path)), perms(restore_perms)
    {
    }

    PermissionRestoreGuard(const PermissionRestoreGuard&) = delete;
    auto operator=(const PermissionRestoreGuard&) -> PermissionRestoreGuard& = delete;
    PermissionRestoreGuard(PermissionRestoreGuard&& other) noexcept
        : path(std::exchange(other.path, {})), perms(other.perms)
    {
    }
    auto operator=(PermissionRestoreGuard&& other) noexcept -> PermissionRestoreGuard&
    {
        if (this != &other)
        {
            restore();
            path = std::exchange(other.path, {});
            perms = other.perms;
        }
        return *this;
    }

    ~PermissionRestoreGuard()
    {
        restore();
    }

private:
    void restore() const
    {
        std::error_code err_code;
        if (!path.empty()) { fs::permissions(path, perms, fs::perm_options::replace, err_code); }
    }
};

struct TempFile
{
    std::string path;

    explicit TempFile(const std::string& filename) : path(filename)
    {
        // if old file exists — delete it
        std::error_code err_code;
        std::filesystem::remove(path, err_code);
    }

    ~TempFile()
    {
        std::error_code err_code;
        if (!path.empty()) { std::filesystem::remove(path, err_code); }
    }

    TempFile(const TempFile&) = delete;
    TempFile& operator=(const TempFile&) = delete;
    TempFile(TempFile&& other) noexcept : path(std::exchange(other.path, {})) {}
    auto operator=(TempFile&& other) noexcept -> TempFile&
    {
        if (this != &other)
        {
            std::error_code err_code;
            if (!path.empty()) { std::filesystem::remove(path, err_code); }
            path = std::exchange(other.path, {});
        }
        return *this;
    }

    void write(const std::string& content) const
    {
        std::ofstream out(path);
        out << content;
    }

    const char* c_str() const { return path.c_str(); }
    operator std::string() const { return path; }
};
