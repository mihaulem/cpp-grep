#pragma once
#include <filesystem>
#include <fstream>
#include <string>

namespace fs = std::filesystem;

// RAII wrapper for temporary directories used in tests
struct TempDir
{
    std::filesystem::path path;

    TempDir(const std::string& dirname)
    {
        path = std::filesystem::temp_directory_path() / dirname;
        std::filesystem::create_directory(path);
    }

    ~TempDir()
    {
        try
        {
            std::filesystem::remove_all(path);
        }
        catch (...)
        {
            // ignore
        }
    }

    // Utility: create a file inside the directory
    std::string create_file(const std::string& name, const std::string& content)
    {
        auto file_path = (path / name).string();
        std::ofstream out(file_path);
        out << content;
        return file_path;
    }

    TempDir create_subdir(const std::string& name) const
    {
        fs::path new_path = path / name;
        fs::create_directory(new_path);

        return TempDir(new_path);
    }
};

struct TempFile
{
    std::string path;

    explicit TempFile(const std::string& filename) : path(filename)
    {
        // if old file exists — delete it
        std::error_code ec;
        std::filesystem::remove(path, ec);
    }

    ~TempFile()
    {
        std::error_code ec;
        std::filesystem::remove(path, ec);
    }

    void write(const std::string& content) const
    {
        std::ofstream out(path);
        out << content;
    }

    const char* c_str() const { return path.c_str(); }
    operator std::string() const { return path; }
};