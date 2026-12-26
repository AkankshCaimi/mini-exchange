#pragma once

// How the programs tell whoever started them what happened.
enum ExitCode : int {
    kOk = 0,
    kWrongAnswer = 1,
    kBadUsageOrSystemError = 2,
    kOtherProgramDied = 3,
};
