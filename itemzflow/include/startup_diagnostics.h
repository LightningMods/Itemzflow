#pragma once

#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <unordered_set>

namespace startup_diagnostics
{
enum class FilePresence { present, missing, error };
enum class FavoritesResult { loaded, missing, error };

inline FilePresence file_presence(const std::string& path)
{
    std::error_code error;
    const auto status = std::filesystem::symlink_status(path, error);
    if (error == std::errc::no_such_file_or_directory ||
        (!error && status.type() == std::filesystem::file_type::not_found))
        return FilePresence::missing;
    return error ? FilePresence::error : FilePresence::present;
}

// UK English has no separate bundled translation: the existing caller will
// try US English and, if necessary, the embedded English fallback.
constexpr bool expected_english_fallback(int language, FilePresence presence)
{
    return language == 18 && presence == FilePresence::missing;
}

constexpr bool ini_loaded(int result) { return result == 0; }
constexpr bool shader_created(unsigned int program) { return program != 0; }

inline FavoritesResult load_favorites(const std::string& path,
                                      std::unordered_set<std::string>& result)
{
    const auto presence = file_presence(path);
    if (presence == FilePresence::missing)
    {
        result.clear();
        return FavoritesResult::missing;
    }
    std::error_code error;
    if (presence == FilePresence::error ||
        !std::filesystem::is_regular_file(path, error) || error)
        return FavoritesResult::error;

    std::ifstream file(path);
    if (!file)
        return FavoritesResult::error;
    std::unordered_set<std::string> loaded;
    std::string line;
    while (std::getline(file, line))
    {
        // A binary/NUL-containing file is not the text favorites format.
        if (line.find('\0') != std::string::npos)
            return FavoritesResult::error;
        loaded.insert(line);
    }
    if (file.bad() || !file.eof())
        return FavoritesResult::error;
    result.swap(loaded); // only replace data after a successful complete read
    return FavoritesResult::loaded;
}
}
