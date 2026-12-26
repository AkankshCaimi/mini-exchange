#pragma once

// Lets each of two programs tell whether the other is still running.
//
// Each program locks its own byte of a small file for as long as it lives. The
// operating system drops the lock when the program ends, however it ends, even
// if it was killed. Checking a process id instead could be fooled, because ids
// are reused. The empty file stays behind in /tmp on purpose: deleting it could
// leave two programs holding locks on different files.

#include <fcntl.h>
#include <unistd.h>

#include <string>

#include "system_error.hpp"

enum class Role : off_t { creator = 0, joiner = 1 };

class Presence {
public:
    Presence(const std::string& name, Role mine) : mine_(mine) {
        const std::string path = "/tmp/" + name + ".lock";
        file_ = ::open(path.c_str(), O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0600);
        if (file_ == -1) throw_errno("cannot open " + path);
    }
    ~Presence() { ::close(file_); }  // also drops our lock
    Presence(const Presence&) = delete;
    Presence& operator=(const Presence&) = delete;

    // Marks this program as running. Throws if another already has this role.
    void announce() {
        struct flock lock = byte(mine_);
        if (::fcntl(file_, F_SETLK, &lock) == -1) {
            throw_errno("another program already has this role");
        }
    }

    // True if some other program holds the role. Doesn't take the lock itself.
    bool is_running(Role role) const {
        struct flock lock = byte(role);
        if (::fcntl(file_, F_GETLK, &lock) == -1) throw_errno("cannot check the lock");
        return lock.l_type != F_UNLCK;
    }

    bool other_is_running() const {
        return is_running(mine_ == Role::creator ? Role::joiner : Role::creator);
    }

private:
    static struct flock byte(Role role) {
        struct flock lock{};
        lock.l_type = F_WRLCK;
        lock.l_whence = SEEK_SET;
        lock.l_start = static_cast<off_t>(role);
        lock.l_len = 1;
        return lock;
    }

    int file_ = -1;
    Role mine_;
};
