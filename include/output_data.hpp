#include <filesystem>
#include <iostream>
#include <chrono>

namespace fs = std::filesystem;

void print_output_to_cmd(   const int&,
                            const std::atomic_uint&,
                            const std::atomic_uint&,
                            const std::string&,
                            const std::string&, 
                            const size_t&, 
                            const int&);

template<typename KeyType, typename ValueType>
void write_data_to_result_file(std::ofstream& file, std::vector<std::pair<KeyType, std::vector<ValueType>>>& results)
{
    std::sort(  results.begin(), 
                results.end(), 
                [](const auto& a, const auto& b) {return a.second.size() > b.second.size();});

    for (const auto& pair : results) 
    {
        file << "In file: " << pair.first << "\n";
        for (const auto& int_str_pair : pair.second) 
        {
            file << "\tLine"<< int_str_pair.first << " : " << int_str_pair.second << " : \n";
        }
        file << "\n";
    }
}

template<typename KeyType, typename ValueType>
void write_data_to_log_file(std::ofstream& file, std::vector<std::pair<KeyType, std::vector<ValueType>>>& logs)
{

    for (const auto& pair : logs) 
    {
        file << "[Thread "<<pair.first << "]\n";
        for (const auto& int_str_pair : pair.second) 
        {
            file <<"\t"<< std::to_string(int_str_pair.first) <<" matches found in" << int_str_pair.second << std::endl;
        }
        file << std::endl;
    }

}

template<typename KeyType, typename ValueType, typename WriteFunc>
void write_program_data(const std::string& file_name, 
                        std::vector<std::pair<KeyType, std::vector<ValueType>>>& data,
                        WriteFunc writing_func)
{
    // Відкриття файлу
    std::ofstream file(file_name);
    if (!file) 
    {
        std::cerr << "Error: could not open file: " << file_name << "\n";
        return;
    }

    // Викликаємо передану лямбду-записувач
    writing_func(file, data);
}

int get_elapsed_time(   const std::chrono::_V2::system_clock::time_point, 
                        const std::chrono::_V2::system_clock::time_point);
