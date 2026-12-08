/*
 * trans.c - Matrix transpose B = A^T
 *
 * Each transpose function must have a prototype of the form:
 * void trans(int M, int N, int A[N][M], int B[M][N]);
 *
 * A transpose function is evaluated by counting the number of misses
 * on a 1KB direct mapped cache with a block size of 32 bytes.
 */
#include <stdio.h>
#include "cachelab.h"

int is_transpose(int M, int N, int A[N][M], int B[M][N]);

/*
 * transpose_submit - This is the solution transpose function that you
 *     will be graded on for Part B of the assignment. Do not change
 *     the description string "Transpose submission", as the driver
 *     searches for that string to identify the transpose function to
 *     be graded.
 */
char transpose_submit_desc[] = "Transpose submission";
void transpose_submit(int M, int N, int A[N][M], int B[M][N])
{
    int i, k, bi, bj;
    int v[8];

    if (M == 32 && N == 32) {
        /*
         * 32x32: every row of A and of B is four blocks, and rows that
         * differ by 8 land in the same four sets.  An 8x8 block therefore
         * maps row i of A and column-block i of B onto the same sets, so
         * one A row is read into eight registers before any B write.
         */
        for (bi = 0; bi < 32; bi += 8) {
            for (bj = 0; bj < 32; bj += 8) {
                for (i = bi; i < bi + 8; i++) {
                    for (k = 0; k < 8; k++)
                        v[k] = A[i][bj + k];
                    for (k = 0; k < 8; k++)
                        B[bj + k][i] = v[k];
                }
            }
        }
    } else if (M == 64 && N == 64) {
        /*
         * 64x64: a row is eight blocks, so eight consecutive rows of B
         * cover only four sets and collide pairwise.  Split every 8x8
         * block into 4x4 quadrants: move the top-right quadrant of A into
         * the top-right of B as a staging area, then swap it with the
         * bottom-left quadrant, which lands in its final place.
         */
        for (bi = 0; bi < 64; bi += 8) {
            for (bj = 0; bj < 64; bj += 8) {
                for (i = bi; i < bi + 4; i++) {
                    for (k = 0; k < 8; k++)
                        v[k] = A[i][bj + k];
                    for (k = 0; k < 4; k++)
                        B[bj + k][i] = v[k];
                    for (k = 0; k < 4; k++)
                        B[bj + k][i + 4] = v[4 + k];
                }
                for (i = bj; i < bj + 4; i++) {
                    for (k = 0; k < 4; k++)
                        v[k] = A[bi + 4 + k][i];
                    for (k = 0; k < 4; k++)
                        v[4 + k] = B[i][bi + 4 + k];
                    for (k = 0; k < 4; k++)
                        B[i][bi + 4 + k] = v[k];
                    for (k = 0; k < 4; k++)
                        B[i + 4][bi + k] = v[4 + k];
                }
                for (i = bj + 4; i < bj + 8; i++) {
                    for (k = 0; k < 4; k++)
                        v[k] = A[bi + 4 + k][i];
                    for (k = 0; k < 4; k++)
                        B[i][bi + 4 + k] = v[k];
                }
            }
        }
    } else {
        /*
         * Other sizes (61x67 in the grader): 17 rows by 4 columns tiles.
         * Four columns keep the working set small and every A row read is
         * reused by four B writes.
         */
        for (bi = 0; bi < N; bi += 17) {
            for (bj = 0; bj < M; bj += 4) {
                int ie = bi + 17 < N ? bi + 17 : N;
                int je = bj + 4 < M ? bj + 4 : M;
                for (i = bi; i < ie; i++) {
                    for (k = bj; k < je; k++)
                        v[k - bj] = A[i][k];
                    for (k = bj; k < je; k++)
                        B[k][i] = v[k - bj];
                }
            }
        }
    }
}

/*
 * You can define additional transpose functions below. We've defined
 * a simple one below to help you get started.
 */

/*
 * trans - A simple baseline transpose function, not optimized for the cache.
 */
char trans_desc[] = "Simple row-wise scan transpose";
void trans(int M, int N, int A[N][M], int B[M][N])
{
    int i, j, tmp;

    for (i = 0; i < N; i++) {
        for (j = 0; j < M; j++) {
            tmp = A[i][j];
            B[j][i] = tmp;
        }
    }

}

/*
 * registerFunctions - This function registers your transpose
 *     functions with the driver.  At runtime, the driver will
 *     evaluate each of the registered functions and summarize their
 *     performance. This is a handy way to experiment with different
 *     transpose strategies.
 */
void registerFunctions()
{
    /* Register your solution function */
    registerTransFunction(transpose_submit, transpose_submit_desc);

    /* Register any additional transpose functions */
    registerTransFunction(trans, trans_desc);

}

/*
 * is_transpose - This helper function checks if B is the transpose of
 *     A. You can check the correctness of your transpose by calling
 *     it before returning from the transpose function.
 */
int is_transpose(int M, int N, int A[N][M], int B[M][N])
{
    int i, j;

    for (i = 0; i < N; i++) {
        for (j = 0; j < M; ++j) {
            if (A[i][j] != B[j][i]) {
                return 0;
            }
        }
    }
    return 1;
}

