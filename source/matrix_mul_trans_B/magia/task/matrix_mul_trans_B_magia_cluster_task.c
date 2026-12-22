#include "tile.h"

#include "play.h"

#include "matrix_mul_trans_B_params.h"

static void matrix_mul_trans_B_magia_cluster(void *arg)
{
    volatile matrix_mul_trans_B_params_t *params;
    const play_fmt_t * restrict src_a;
    const play_fmt_t * restrict src_b;
    play_fmt_t * restrict dst;
    int row_start;
    int rows_pair;
    int row_end;
    int dim_M;
    int dim_N;
    int dim_P;
    int block;
    int left;
    int id;
    int m, n, p;

    params = arg;
    src_a = params->src_a;
    src_b = params->src_b;
    dst = params->dst;
    dim_M = params->dim_M;
    dim_N = params->dim_N;
    dim_P = params->dim_P;

    id = cl_core_id();
    block = dim_P / NUM_CORES;
    left = dim_P % NUM_CORES;
    row_start = id * block + (id < left ? id : left);
    row_end = row_start + block + (id < left ? 1 : 0);
    rows_pair = row_start + ((row_end - row_start) & ~1);

    for (p = row_start; p < rows_pair; p += 2) {
        const play_fmt_t *src_b0;
        const play_fmt_t *src_b1;

        src_b0 = &src_b[p * dim_N];
        src_b1 = &src_b[(p + 1) * dim_N];

        for (m = 0; (m + 1) < dim_M; m += 2) {
            const play_fmt_t *src_a0;
            const play_fmt_t *src_a1;
            float sum00, sum01;
            float sum10, sum11;

            src_a0 = &src_a[m * dim_N];
            src_a1 = &src_a[(m + 1) * dim_N];
            sum00 = 0;
            sum01 = 0;
            sum10 = 0;
            sum11 = 0;
            for (n = 0; n < dim_N; n++) {
                float a0, a1;
                float b0, b1;

                a0 = src_a0[n];
                a1 = src_a1[n];
                b0 = src_b0[n];
                b1 = src_b1[n];

                sum00 += a0 * b0;
                sum01 += a0 * b1;
                sum10 += a1 * b0;
                sum11 += a1 * b1;
            }

            dst[m * dim_P + p] = sum00;
            dst[m * dim_P + (p + 1)] = sum01;
            dst[(m + 1) * dim_P + p] = sum10;
            dst[(m + 1) * dim_P + (p + 1)] = sum11;
        }

        if (m < dim_M) {    /* odd dim_M: last row of A, 1x2 block */
            const play_fmt_t *src_a0;
            float sum0, sum1;

            src_a0 = &src_a[m * dim_N];
            sum0 = 0;
            sum1 = 0;
            for (n = 0; n < dim_N; n++) {
                float a0;

                a0 = src_a0[n];
                sum0 += a0 * src_b0[n];
                sum1 += a0 * src_b1[n];
            }

            dst[m * dim_P + p] = sum0;
            dst[m * dim_P + (p + 1)] = sum1;
        }
    }

    if (p < row_end) {      /* odd number of rows of B for this core: last row, 2x1 blocks then 1x1 */
        const play_fmt_t *src_b0;

        src_b0 = &src_b[p * dim_N];

        for (m = 0; (m + 1) < dim_M; m += 2) {
            const play_fmt_t *src_a0;
            const play_fmt_t *src_a1;
            float sum0, sum1;

            src_a0 = &src_a[m * dim_N];
            src_a1 = &src_a[(m + 1) * dim_N];
            sum0 = 0;
            sum1 = 0;
            for (n = 0; n < dim_N; n++) {
                float b0;

                b0 = src_b0[n];
                sum0 += src_a0[n] * b0;
                sum1 += src_a1[n] * b0;
            }

            dst[m * dim_P + p] = sum0;
            dst[(m + 1) * dim_P + p] = sum1;
        }

        if (m < dim_M) {
            const play_fmt_t *src_a0;
            float sum0;

            src_a0 = &src_a[m * dim_N];
            sum0 = 0;
            for (n = 0; n < dim_N; n++)
                sum0 += src_a0[n] * src_b0[n];

            dst[m * dim_P + p] = sum0;
        }
    }

#if NUM_CORES > 1
    cl_eu_team_barrier();
#endif
}

int matrix_mul_trans_B_magia_cluster_task(void *params)
{
    cl_eu_team_fork(NUM_CORES, matrix_mul_trans_B_magia_cluster, params);

    return 0;
}
