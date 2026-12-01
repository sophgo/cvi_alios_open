/*
 * AliOS signal() declaration stub.
 * posix/signal.h provides SIG_* macros but not signal() function declaration.
 */
#ifndef _SIGNAL_DECL_H_
#define _SIGNAL_DECL_H_

#include <signal.h>
sighandler_t signal(int signum, sighandler_t handler);

#endif
