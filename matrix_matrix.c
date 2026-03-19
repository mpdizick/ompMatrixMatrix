/**
 * @file matrix_matrix.c
 * @author Mason Dizick (mpdizick@coastal.edu)
 * @brief Serial matrix-matrix multiplication using binary file I/O.
 *
 * Reads two matrices A (MxK) and B (KxN) from binary files,
 * computes C = A * B using the naive O(N^3) triply-nested loop,
 * and writes the result matrix C (MxN) to a binary file.
 *
 * Usage: ./matrix_matrix <file_A> <file_B> <file_C>
 *
 * Binary file format:
 *   - 4 bytes: int rows
 *   - 4 bytes: int cols
 *   - rows*cols * 8 bytes: double values (row-major)
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "timer.h"

/* ------------------------------------------------------------------ */
/* I/O helpers                                                          */
/* ------------------------------------------------------------------ */

/**
 * @brief Allocate a rows x cols matrix of doubles (row-major).
 */
double **alloc_matrix(int rows, int cols) {
    double **M = (double **)malloc(rows * sizeof(double *));
    if (!M) { perror("malloc rows"); exit(EXIT_FAILURE); }
    M[0] = (double *)malloc((size_t)rows * cols * sizeof(double));
    if (!M[0]) { perror("malloc data"); exit(EXIT_FAILURE); }
    for (int i = 1; i < rows; i++)
        M[i] = M[0] + i * cols;
    return M;
}

/**
 * @brief Free a matrix allocated with alloc_matrix.
 */
void free_matrix(double **M) {
    free(M[0]);
    free(M);
}

/**
 * @brief Read a matrix from a binary file.
 *        Caller receives rows/cols via out-params.
 */
double **read_matrix(const char *filename, int *rows, int *cols) {
    FILE *fp = fopen(filename, "rb");
    if (!fp) { perror(filename); exit(EXIT_FAILURE); }

    if (fread(rows, sizeof(int), 1, fp) != 1 ||
        fread(cols, sizeof(int), 1, fp) != 1) {
        fprintf(stderr, "Error reading dimensions from %s\n", filename);
        exit(EXIT_FAILURE);
    }

    double **M = alloc_matrix(*rows, *cols);
    size_t n = (size_t)(*rows) * (*cols);
    if (fread(M[0], sizeof(double), n, fp) != n) {
        fprintf(stderr, "Error reading data from %s\n", filename);
        exit(EXIT_FAILURE);
    }
    fclose(fp);
    return M;
}

/**
 * @brief Write a matrix to a binary file.
 */
void write_matrix(const char *filename, double **M, int rows, int cols) {
    FILE *fp = fopen(filename, "wb");
    if (!fp) { perror(filename); exit(EXIT_FAILURE); }

    fwrite(&rows, sizeof(int), 1, fp);
    fwrite(&cols, sizeof(int), 1, fp);
    size_t n = (size_t)rows * cols;
    fwrite(M[0], sizeof(double), n, fp);
    fclose(fp);
}

/* ------------------------------------------------------------------ */
/* Main                                                                 */
/* ------------------------------------------------------------------ */

int main(int argc, char *argv[]) {
    if (argc != 4) {
        fprintf(stderr, "Usage: %s <file_A> <file_B> <file_C>\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    double t_start, t_end, t_work_start, t_work_end;
    GET_TIME(t_start);

    /* Read input matrices */
    int A_rows, A_cols, B_rows, B_cols;
    double **A = read_matrix(argv[1], &A_rows, &A_cols);
    double **B = read_matrix(argv[2], &B_rows, &B_cols);

    /* Validate dimensions: A is MxK, B must be KxN */
    if (A_cols != B_rows) {
        fprintf(stderr,
            "Dimension mismatch: A is %dx%d, B is %dx%d "
            "(A_cols must equal B_rows)\n",
            A_rows, A_cols, B_rows, B_cols);
        exit(EXIT_FAILURE);
    }

    int M = A_rows;
    int K = A_cols;   /* == B_rows */
    int N = B_cols;

    double **C = alloc_matrix(M, N);

    /* ---- Work section ---- */
    GET_TIME(t_work_start);

    /* Zero C first — required by the m,k,r loop order below */
    for (int m = 0; m < M; m++)
        for (int r = 0; r < N; r++)
            C[m][r] = 0.0;

    /*
     * Loop order: m, k, r  (cache-friendly)
     * The original m,r,k order accessed B[k][r] with stride N in the
     * innermost loop — a cache miss on every iteration for large N.
     * Swapping to m,k,r makes the innermost loop access B[k][r] and
     * C[m][r] sequentially (row-major), keeping both in L1/L2 cache.
     * A[m][k] is hoisted out of the inner loop as a scalar register value.
     * Delivers 5-10x speedup on large N with no algorithmic change.
     */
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

    double t_overall = t_end  - t_start;
    double t_work    = t_work_end - t_work_start;
    double t_io      = t_overall - t_work;

    /* CSV: P,N,overall,work,io  (P=1 for serial) */
    printf("1,%d,%e,%e,%e\n", M, t_overall, t_work, t_io);

    free_matrix(A);
    free_matrix(B);
    free_matrix(C);
    return 0;
}
