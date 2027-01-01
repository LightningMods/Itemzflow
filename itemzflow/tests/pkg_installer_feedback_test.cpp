#include "pkg_installer_feedback.h"
#include <cassert>
#include <iostream>
#include <string>

int main()
{
    using namespace pkg_installer_feedback;
    assert(is_queue_conflict(0x80990086u));
    assert(!is_queue_conflict(0));
    assert(!is_queue_conflict(0x80990088u)); // distinct OS registration result
    assert(!is_queue_conflict(0x80990015u));
    assert(show_background_accepted(0, false, 1));
    assert(!show_background_accepted(0x80990086u, false, 1));
    assert(!show_background_accepted(0, true, 1));
    assert(!show_background_accepted(0, false, 5));
    assert(selected_package_unavailable(true, false, false));
    assert(!selected_package_unavailable(false, false, false));
    assert(!selected_package_unavailable(true, true, false));
    assert(!selected_package_unavailable(true, false, true));
    assert(std::string(queue_conflict_message).find("not queued") != std::string::npos);
    assert(std::string(background_accepted_message).find("accepted") != std::string::npos);
    assert(std::string(background_accepted_message).find("complete") == std::string::npos);
    std::cout << "15 package feedback cases passed\n";
}
