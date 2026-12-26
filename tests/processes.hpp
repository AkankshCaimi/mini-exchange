#pragma once

// Starting, stopping and checking other programs from a test.

#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

#include <chrono>
#include <cstdio>
#include <string>
#include <thread>
#include <vector>

// The folder a program is in, from its argv[0], with the final slash.
inline std::string folder_of(const std::string& program) {
    return program.substr(0, program.rfind('/') + 1);
}

inline pid_t start(std::string program, std::vector<std::string> arguments) {
    std::vector<char*> argv{program.data()};
    for (std::string& argument : arguments) argv.push_back(argument.data());
    argv.push_back(nullptr);
    std::fflush(stdout);
    const pid_t pid = fork();
    if (pid == 0) {
        execv(program.c_str(), argv.data());
        _exit(127);
    }
    return pid;
}

inline void let_it_run() { std::this_thread::sleep_for(std::chrono::milliseconds(300)); }

// Returns the exit code, or -1 if the program was killed or took over a minute.
inline int finish_of(pid_t pid) {
    int status = 0;
    for (int i = 0; i < 6000; ++i) {
        if (waitpid(pid, &status, WNOHANG) == pid) {
            return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    std::printf("  still running after a minute\n");
    kill(pid, SIGKILL);
    waitpid(pid, &status, 0);
    return -1;
}
