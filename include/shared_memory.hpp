#pragma once

// One object of type T, in memory that two programs can both see.

#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include <new>
#include <string>
#include <utility>

#include "system_error.hpp"

template <typename T>
class SharedMemory {
public:
    // Makes a fresh object. macOS lets shared memory be given a size only once,
    // so anything left by an earlier run is removed, not reused.
    static SharedMemory create(const std::string& name) {
        const std::string path = "/" + name;
        ::shm_unlink(path.c_str());
        const int file = ::shm_open(path.c_str(), O_CREAT | O_EXCL | O_RDWR, 0600);
        if (file == -1) throw_errno("cannot create shared memory " + path);
        if (::ftruncate(file, sizeof(T)) == -1) {
            const int error = errno;
            ::close(file);
            ::shm_unlink(path.c_str());
            errno = error;
            throw_errno("cannot size shared memory " + path);
        }
        void* memory = map(file, path);
        return SharedMemory(new (memory) T(), path);
    }

    // Opens the object that another program has already made.
    static SharedMemory open(const std::string& name) {
        const std::string path = "/" + name;
        const int file = ::shm_open(path.c_str(), O_RDWR, 0);
        if (file == -1) throw_errno("cannot open shared memory " + path);
        return SharedMemory(std::launder(static_cast<T*>(map(file, path))), "");
    }

    ~SharedMemory() {
        if (object_ == nullptr) return;
        ::munmap(object_, sizeof(T));
        if (!created_path_.empty()) ::shm_unlink(created_path_.c_str());
    }
    SharedMemory(const SharedMemory&) = delete;
    SharedMemory& operator=(const SharedMemory&) = delete;

    T& operator*() const { return *object_; }
    T* operator->() const { return object_; }

private:
    SharedMemory(T* object, std::string created_path)
        : object_(object), created_path_(std::move(created_path)) {}

    // Maps the memory and closes the file, which the mapping doesn't need.
    static void* map(int file, const std::string& path) {
        struct stat info{};
        const bool big_enough =
            ::fstat(file, &info) == 0 && info.st_size >= static_cast<off_t>(sizeof(T));
        void* memory = MAP_FAILED;
        if (big_enough) {
            memory = ::mmap(nullptr, sizeof(T), PROT_READ | PROT_WRITE, MAP_SHARED, file, 0);
        } else {
            errno = EINVAL;
        }
        const int error = errno;
        ::close(file);
        errno = error;
        if (memory == MAP_FAILED) throw_errno("cannot map shared memory " + path);
        return memory;
    }

    T* object_;
    std::string created_path_;  // empty if another program made it
};
