/**
 * @file quinn.h
 * @author Mason Dizick (mpdizick@coastal.edu)
 * @brief Quinn's data distribution macros for balanced 1-D block decomposition.
 *
 * These macros evenly distribute N data items across P processes/threads.
 * When N is not evenly divisible by P, the first (N % P) processes each
 * receive one extra element, keeping load imbalance at most 1 item.
 *
 * Reference: Michael J. Quinn, "Parallel Programming in C with MPI and OpenMP"
 */

#ifndef QUINN_H
#define QUINN_H

/**
 * @brief First element owned by process/thread id (0-indexed).
 * @param id   Process/thread rank (0 .. p-1)
 * @param p    Total number of processes/threads
 * @param n    Total number of data items
 */
#define BLOCK_LOW(id, p, n)  ((id) * (n) / (p))

/**
 * @brief Last element owned by process/thread id (0-indexed, inclusive).
 */
#define BLOCK_HIGH(id, p, n) (BLOCK_LOW((id)+1, p, n) - 1)

/**
 * @brief Number of elements owned by process/thread id.
 */
#define BLOCK_SIZE(id, p, n) (BLOCK_LOW((id)+1, p, n) - BLOCK_LOW(id, p, n))

/**
 * @brief Which process/thread owns element index j.
 */
#define BLOCK_OWNER(j, p, n) (((p) * ((j)+1) - 1) / (n))

#endif /* QUINN_H */