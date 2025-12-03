#pragma once
#include <string>
#include <fstream>
#include <filesystem>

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
        try {
            std::filesystem::remove_all(path);
        } catch (...) {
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


// RAII wrapper for temporary files used in tests
struct TempFile 
{
    std::string path;

    TempFile(const std::string& filename, const std::string& content = "")
    {
        path = (std::filesystem::temp_directory_path() / filename).string();
        std::ofstream out(path);
        out << content;
    }

    ~TempFile()
    {
        try {
            std::filesystem::remove(path);
        } catch(...) {
            // ignore errors
        }
    }
};