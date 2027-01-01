#include "startup_diagnostics.h"
#include "ini.h"
#include <cassert>
#include <chrono>
#include <iostream>
#include <unordered_map>

static int insert_entry(void* context, const char*, const char* name,
                        const char* value, int)
{
    static_cast<std::unordered_map<std::string, std::string>*>(context)->emplace(name, value);
    return 1;
}

int main()
{
    using namespace startup_diagnostics;
    const auto root = std::filesystem::temp_directory_path() /
        ("itemzflow-startup-test-" + std::to_string(
             std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(root);
    const auto file = (root / "favorites.dat").string();
    std::unordered_set<std::string> result{"old"};
    assert(file_presence(file) == FilePresence::missing);
    assert(load_favorites(file, result) == FavoritesResult::missing);
    assert(result.empty());
    { std::ofstream f(file); f << "SYNTHETIC1\nSYNTHETIC2\n"; }
    assert(load_favorites(file, result) == FavoritesResult::loaded);
    assert(result == (std::unordered_set<std::string>{"SYNTHETIC1", "SYNTHETIC2"}));
    assert(file_presence(file + "/child") == FilePresence::error);
    { std::ofstream f(file, std::ios::binary); f.write("bad\0record", 10); }
    assert(load_favorites(file, result) == FavoritesResult::error);
    assert(result.count("SYNTHETIC1")); // not replaced by partial corrupt input
    assert(load_favorites(root.string(), result) == FavoritesResult::error);
    const auto link = root / "dangling.dat";
    std::filesystem::create_symlink(root / "missing-target", link);
    assert(file_presence(link.string()) == FilePresence::present);
    assert(load_favorites(link.string(), result) == FavoritesResult::error);
    assert(!expected_english_fallback(18, FilePresence::error));
    assert(!expected_english_fallback(18, FilePresence::present));
    assert(expected_english_fallback(18, FilePresence::missing));
    assert(!expected_english_fallback(21, FilePresence::missing));
    assert(ini_loaded(0) && !ini_loaded(-1) && !ini_loaded(42));
    const auto lang = (root / "lang.ini").string();
    std::unordered_map<std::string, std::string> translation;
    { std::ofstream f(lang); f << "first=good\nmalformed line\n"; }
    assert(!ini_loaded(ini_parse(lang.c_str(), insert_entry, &translation)));
    { std::ofstream f(lang); f << "first=good\nsecond=valid\n"; }
    translation.clear();
    assert(ini_loaded(ini_parse(lang.c_str(), insert_entry, &translation)));
    assert(translation.at("second") == "valid");
    assert(shader_created(1) && !shader_created(0));
    std::filesystem::remove_all(root);
    std::cout << "Startup diagnostic, locale fallback, favorites and shader checks passed\n";
}
