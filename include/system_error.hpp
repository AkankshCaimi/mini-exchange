#pragma once

#include <cerrno>
#include <string>
#include <system_error>

// Turns the error left by a failed system call into an exception.
[[noreturn]] inline void throw_errno(const std::string& what) {
    throw std::system_error(errno, std::generic_category(), what);
}
