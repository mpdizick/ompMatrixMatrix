/**
 * @file timer.h
 * @author Mason Dizick (mpdizick@coastal.edu)
 * @brief High-resolution wall-clock timer using clock_gettime.
 *
 * Usage:
 *   double t_start, t_end;
 *   GET_TIME(t_start);
 *   // ... work ...
 *   GET_TIME(t_end);
 *   printf("Elapsed: %f seconds\n", t_end - t_start);
 */

#ifndef TIMER_H
#define TIMER_H

#if !defined(_POSIX_C_SOURCE) || (_POSIX_C_SOURCE < 199309L)
#  define _POSIX_C_SOURCE 199309L
#endif

#include <time.h>

/**
 * @brief Store the current wall-clock time (in seconds) into variable @p now.
 * @param now  A double variable to receive the timestamp.
 */
#define GET_TIME(now) \
    do { \
        struct timespec _ts; \
        clock_gettime(CLOCK_MONOTONIC, &_ts); \
        (now) = (double)_ts.tv_sec + (double)_ts.tv_nsec * 1e-9; \
    } while (0)

#endif /* TIMER_H */