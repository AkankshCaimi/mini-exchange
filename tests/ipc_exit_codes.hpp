#pragma once

// How ipc_sender and ipc_receiver tell ipc_test what happened.
enum IpcExitCode : int {
    kOk = 0,
    kDamagedMessage = 1,
    kBadUsageOrSystemError = 2,
    kOtherProgramDied = 3,
};
