#pragma once

#include <cstdint>

// File-browser feedback only. These predicates never change or retry an OS
// task, cancel a download, or alter any package validation.
namespace pkg_installer_feedback
{
constexpr std::uint32_t queue_conflict = 0x80990086u;

constexpr bool is_queue_conflict(std::uint32_t result)
{
    return result == queue_conflict;
}

constexpr bool show_background_accepted(std::uint32_t start_result,
                                        bool show_progress, int package_count)
{
    return start_result == 0 && !show_progress && package_count == 1;
}

constexpr bool selected_package_unavailable(bool package_browser,
                                            bool regular_file, bool directory)
{
    return package_browser && !regular_file && !directory;
}

constexpr const char* queue_conflict_message =
    "Package was not queued (0x80990086). The PS4 reports a conflicting "
    "installation task. Open Notifications / Downloads to check its status. "
    "If needed, cancel only the existing task there and retry.";

constexpr const char* background_accepted_message =
    "The PS4 accepted the installation request. Check Notifications / Downloads "
    "for progress and errors.";

constexpr const char* unavailable_message =
    "The selected file or directory is no longer accessible. Check the connected "
    "storage and try again.";
}
