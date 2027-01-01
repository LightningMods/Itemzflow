#include "file_browser_filename.h"

#include <cassert>
#include <iostream>

// A deterministic host font model: ASCII is 12 px, wide Latin letters are
// 24 px, multibyte characters are 30 px. No console or external media needed.
static float measure(const std::string& value)
{
    float result = 0;
    for (std::size_t offset = 0; offset < value.size();)
    {
        const auto next = file_browser_filename::next_character(value, offset);
        result += next > offset + 1 ? 30.f : value[offset] == 'W' ? 24.f : 12.f;
        offset = next;
    }
    return result;
}

static void verify(const std::string& name, float width, std::size_t minimum_pages)
{
    const auto pages = file_browser_filename::pages(name, width, measure);
    assert(pages.size() >= minimum_pages);
    std::string reconstructed;
    for (const auto& page : pages)
    {
        assert(!page.empty());
        assert(measure(page) <= width);
        assert((static_cast<unsigned char>(page.front()) & 0xc0) != 0x80);
        reconstructed += page;
    }
    assert(reconstructed == name); // including file extension and spaces
}

int main()
{
    verify("short.pkg", 1200.f, 1);
    verify("Synthetic file with a long name more than twenty four characters.pkg", 1200.f, 1);
    verify(std::string(251, 'W') + ".pkg", 1675.f, 4);
    verify(std::string(251, 'W') + ".pkg", 1035.f, 6);
    verify(u8"שם קובץ לדוגמה ארוך מאוד 日本語テスト.pkg", 190.f, 2);
    verify("/synthetic/path/with many folders/filename.pkg", 100.f, 2);
    assert(file_browser_filename::pages("", 1200.f, measure).empty());
    assert(file_browser_filename::pages("file.pkg", 0.f, measure).empty());
    assert(file_browser_filename::pages("W", 10.f, measure).empty());
    std::cout << "9 measured filename cases passed\n";
}
