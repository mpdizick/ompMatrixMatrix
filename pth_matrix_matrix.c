/**
 * @file pth_matrix_matrix.c
 * @author Mason Dizick (mpdizick@coastal.edu)
 * @brief Parallel matrix-matrix multiplication using POSIX threads (pthreads).
 *
 * Reads matrices A (MxK) and B (KxN) from binary files, distributes rows of A
 * across threads using the Quinn BLOCK_LOW/BLOCK_HIGH/BLOCK_SIZE macros, computes
 * C = A * B in parallel, and writes the result to a binary file.
 *
 * Usage: ./pth_matrix_matrix <file_A> <file_B> <file_C> <num_threads>
 */

#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include "timer.h"
#include "quinn.h"

/* ------------------------------------------------------------------ */
/* Quinn macros (row decomposition)                                     */
/* ------------------------------------------------------------------ */
/* Already defined in quinn.h, included above.                          */

/* ------------------------------------------------------------------ */
/* Globals shared across threads                                        */
/* ------------------------------------------------------------------ */

static double **A;      /* Input matrix  A : M x K */
static double **B;      /* Input matrix  B : K x N */
static double **C;      /* Output matrix C : M x N */
static int      M, K, N;
static int      num_threads;

/* ------------------------------------------------------------------ */
/* Thread argument                                                      */
/* ------------------------------------------------------------------ */

typedef struct {
    int thread_id;
} thread_arg_t;

/* ------------------------------------------------------------------ */
/* I/O helpers (same as serial version)                                 */
/* ------------------------------------------------------------------ */

double **alloc_matrix(int rows, int cols) {
    double **mat = (double **)malloc(rows * sizeof(double *));
    if (!mat) { perror("malloc rows"); exit(EXIT_FAILURE); }
    mat[0] = (double *)malloc((size_t)rows * cols * sizeof(double));
    if (!mat[0]) { perror("malloc data"); exit(EXIT_FAILURE); }
    for (int i = 1; i < rows; i++)
        mat[i] = mat[0] + i * cols;
    return mat;
}

void free_matrix(double **mat) {
    free(mat[0]);
    free(mat);
}

double **read_matrix(const char *filename, int *rows, int *cols) {
    FILE *fp = fopen(filename, "rb");
    if (!fp) { perror(filename); exit(EXIT_FAILURE); }
    if (fread(rows, sizeof(int), 1, fp) != 1 ||
        fread(cols, sizeof(int), 1, fp) != 1) {
        fprintf(stderr, "Error reading dimensions from %s\n", filename);
        exit(EXIT_FAILURE);
    }
    double **mat = alloc_matrix(*rows, *cols);
    size_t n = (size_t)(*rows) * (*cols);
    if (fread(mat[0], sizeof(double), n, fp) != n) {
        fprintf(stderr, "Error reading data from %s\n", filename);
        exit(EXIT_FAILURE);
    }
    fclose(fp);
    return mat;
}

void write_matrix(const char *filename, double **mat, int rows, int cols) {
    FILE *fp = fopen(filename, "wb");
    if (!fp) { perror(filename); exit(EXIT_FAILURE); }
    fwrite(&rows, sizeof(int), 1, fp);
    fwrite(&cols, sizeof(int), 1, fp);
    fwrite(mat[0], sizeof(double), (size_t)rows * cols, fp);
    fclose(fp);
}

/* ------------------------------------------------------------------ */
/* Thread worker                                                        */
/* ------------------------------------------------------------------ */

/**
 * @brief Each thread computes a contiguous block of rows of C.
 *
 * The Quinn macro BLOCK_LOW / BLOCK_HIGH give each thread a balanced
 * slice of the M rows.  The inner loops are identical to the serial
 * algorithm; only the outer loop bounds differ per thread.
 */
void *multiply_rows(void *arg) {
    thread_arg_t *targ  = (thread_arg_t *)arg;
    int           id    = targ->thread_id;

    int row_start = BLOCK_LOW (id, num_threads, M);
    int row_end   = BLOCK_HIGH(id, num_threads, M);

    /* Zero assigned rows of C first (required by m,k,r order) */
    for (int m = row_start; m <= row_end; m++)
        for (int r = 0; r < N; r++)
            C[m][r] = 0.0;

    /* Cache-friendly m,k,r loop order — see matrix_matrix.c for rationale */
    for (int m = row_start; m <= row_end; m++) {
        for (int k = 0; k < K; k++) {
            double a_mk = A[m][k];
            for (int r = 0; r < N; r++) {
                C[m][r] += a_mk * B[k][r];
            }
        }
    }

    return NULL;
}

/* ------------------------------------------------------------------ */
/* Main                                                                 */
/* ------------------------------------------------------------------ */

int main(int argc, char *argv[]) {
    if (argc != 5) {
        fprintf(stderr,
            "Usage: %s <file_A> <file_B> <file_C> <num_threads>\n",
            argv[0]);
        exit(EXIT_FAILURE);
    }

    num_threads = atoi(argv[4]);
    if (num_threads < 1) {
        fprintf(stderr, "num_threads must be >= 1\n");
        exit(EXIT_FAILURE);
    }

    double t_start, t_end, t_work_start, t_work_end;
    GET_TIME(t_start);

    /* ---- I/O ---- */
    int A_rows, A_cols, B_rows, B_cols;
    A = read_matrix(argv[1], &A_rows, &A_cols);
    B = read_matrix(argv[2], &B_rows, &B_cols);

    if (A_cols != B_rows) {
        fprintf(stderr,
            "Dimension mismatch: A is %dx%d, B is %dx%d\n",
            A_rows, A_cols, B_rows, B_cols);
        exit(EXIT_FAILURE);
    }

    M = A_rows;
    K = A_cols;
    N = B_cols;

    C = alloc_matrix(M, N);

    /* Clamp threads to number of rows */
    if (num_threads > M)
        num_threads = M;

    /* ---- Work section ---- */
    GET_TIME(t_work_start);

    pthread_t    *threads = malloc(num_threads * sizeof(pthread_t));
    thread_arg_t *args    = malloc(num_threads * sizeof(thread_arg_t));
    if (!threads || !args) { perror("malloc threads"); exit(EXIT_FAILURE); }

    for (int t = 0; t < num_threads; t++) {
        args[t].thread_id = t;
        pthread_create(&threads[t], NULL, multiply_rows, &args[t]);
    }
    for (int t = 0; t < num_threads; t++)
        pthread_join(threads[t], NULL);

    GET_TIME(t_work_end);
    /* ---- End work section ---- */

    write_matrix(argv[3], C, M, N);
    GET_TIME(t_end);

    double t_overall = t_end      - t_start;
    double t_work    = t_work_end - t_work_start;
    double t_io      = t_overall  - t_work;

    /* CSV: P,N,overall,work,io */
    printf("%d,%d,%e,%e,%e\n", num_threads, M, t_overall, t_work, t_io);

    free(threads);
    free(args);
    free_matrix(A);
    free_matrix(B);
    free_matrix(C);
    return 0;
}