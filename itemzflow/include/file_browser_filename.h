#pragma once

#include <cstddef>
#include <string>
#include <vector>

// Split a display name into measured pages, preserving the underlying filename
// and never splitting a valid UTF-8 character. The caller supplies the same
// font measurement used by its renderer.
namespace file_browser_filename
{
inline std::size_t next_character(const std::string& text, std::size_t offset)
{
    ++offset;
    while (offset < text.size() &&
           (static_cast<unsigned char>(text[offset]) & 0xc0) == 0x80)
        ++offset;
    return offset;
}

template <typename Measure>
std::vector<std::string> pages(const std::string& name, float width, Measure measure)
{
    std::vector<std::string> result;
    if (width <= 0)
        return result;

    for (std::size_t begin = 0; begin < name.size();)
    {
        std::size_t end = begin;
        while (end < name.size())
        {
            const std::size_t next = next_character(name, end);
            if (measure(name.substr(begin, next - begin)) > width)
                break;
            end = next;
        }
        // A single glyph can be wider than the available space. Do not loop
        // indefinitely or draw text outside the footer in that exceptional case.
        if (end == begin)
            return {};
        result.emplace_back(name.substr(begin, end - begin));
        begin = end;
    }
    return result;
}
} // namespace file_browser_filename
