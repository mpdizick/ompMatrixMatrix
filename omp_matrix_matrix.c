/**
 * @file omp_matrix_matrix.c
 * @author Mason Dizick (mpdizick@coastal.edu)
 * @brief Parallel matrix-matrix multiplication using OpenMP.
 *
 * Reads matrices A (MxK) and B (KxN) from binary files, uses an OpenMP
 * parallel for directive to distribute the outer loop across threads,
 * computes C = A * B, and writes the result to a binary file.
 *
 * Usage: ./omp_matrix_matrix <file_A> <file_B> <file_C> <num_threads>
 *
 * Note: The binary file format is identical to the pthreads and serial
 * versions, so output files are directly comparable.
 */

#include <stdio.h>
#include <stdlib.h>
#include <omp.h>
#include "timer.h"

/* ------------------------------------------------------------------ */
/* I/O helpers                                                          */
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
/* Main                                                                 */
/* ------------------------------------------------------------------ */

int main(int argc, char *argv[]) {
    if (argc != 5) {
        fprintf(stderr,
            "Usage: %s <file_A> <file_B> <file_C> <num_threads>\n",
            argv[0]);
        exit(EXIT_FAILURE);
    }

    int num_threads = atoi(argv[4]);
    if (num_threads < 1) {
        fprintf(stderr, "num_threads must be >= 1\n");
        exit(EXIT_FAILURE);
    }

    /* Set OpenMP thread count */
    omp_set_num_threads(num_threads);

    double t_start, t_end, t_work_start, t_work_end;
    GET_TIME(t_start);

    /* ---- I/O ---- */
    int A_rows, A_cols, B_rows, B_cols;
    double **A = read_matrix(argv[1], &A_rows, &A_cols);
    double **B = read_matrix(argv[2], &B_rows, &B_cols);

    if (A_cols != B_rows) {
        fprintf(stderr,
            "Dimension mismatch: A is %dx%d, B is %dx%d\n",
            A_rows, A_cols, B_rows, B_cols);
        exit(EXIT_FAILURE);
    }

    int M = A_rows;
    int K = A_cols;
    int N = B_cols;

    double **C = alloc_matrix(M, N);

    /* ---- Work section ---- */
    GET_TIME(t_work_start);

    /*
     * Parallelize the outermost loop over rows of A (and C).
     * Each thread gets a private loop variable m; reads of A and B are
     * read-only so no race conditions exist.  Writes to C[m][r] are
     * per-row, so threads write to disjoint memory locations.
     */
    /*
     * Two-pragma approach:
     *  1. Parallel zero of C (each thread zeroes its own row slice)
     *  2. Cache-friendly m,k,r multiply — a_mk hoisted out of inner loop
     * schedule(static) gives the same block partition as Quinn macros.
     */
    #pragma omp parallel for schedule(static)
    for (int m = 0; m < M; m++)
        for (int r = 0; r < N; r++)
            C[m][r] = 0.0;

    #pragma omp parallel for schedule(static)
    for (int m = 0; m < M; m++) {
        for (int k = 0; k < K; k++) {
            double a_mk = A[m][k];
            for (int r = 0; r < N; r++) {
                C[m][r] += a_mk * B[k][r];
            }
        }
    }

    GET_TIME(t_work_end);
    /* ---- End work section ---- */

    write_matrix(argv[3], C, M, N);
    GET_TIME(t_end);

    double t_overall = t_end      - t_start;
    double t_work    = t_work_end - t_work_start;
    double t_io      = t_overall  - t_work;

    /* CSV: P,N,overall,work,io */
    printf("%d,%d,%e,%e,%e\n", num_threads, M, t_overall, t_work, t_io);

    free_matrix(A);
    free_matrix(B);
    free_matrix(C);
    return 0;
}
