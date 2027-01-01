// The keys of a step of the recorded drive, which is runs of steps with the
// same keys. The steps are asked for in order, from 0, which starts it again.
#ifndef DRIVE_KEYS_H
#define DRIVE_KEYS_H

#include "drive.h"

static unsigned keys_at(int step)
{
    static int run, end = -1;
    if (end < 0 || step == 0)
        run = 0, end = drive_runs[0][0];
    while (step >= end && run + 1 < DRIVE_RUNS)
        end += drive_runs[++run][0];
    return step < end ? (unsigned)drive_runs[run][1] : 0;
}

#endif
