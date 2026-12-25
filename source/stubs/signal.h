#pragma once

typedef unsigned int sigset_t;

static inline int sigprocmask(int how, const sigset_t* set, sigset_t* before)
{
    (void)how;
    (void)set;
    (void)before;

    return 0;
}
