#include "tile.h"

#include "play.h"

#include "matrix_mul_trans_A_params.h"

static void matrix_mul_trans_A_magia_cluster(void *arg)
{
    volatile matrix_mul_trans_A_params_t *params;
    const play_fmt_t * restrict src_a;
    const play_fmt_t * restrict src_b;
    play_fmt_t * restrict dst;
    int cols_pair;
    int col_start;
    int col_end;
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
    col_start = id * block + (id < left ? id : left);
    col_end = col_start + block + (id < left ? 1 : 0);
    cols_pair = col_start + ((col_end - col_start) & ~1);

    for (p = col_start; p < cols_pair; p += 2) {
        const play_fmt_t *src_b0;

        src_b0 = &src_b[p];

        for (n = 0; (n + 1) < dim_N; n += 2) {
            const play_fmt_t *src_a0;
            float sum00, sum01;
            float sum10, sum11;

            src_a0 = &src_a[n];
            sum00 = 0;
            sum01 = 0;
            sum10 = 0;
            sum11 = 0;

            for (m = 0; m < dim_M; m++) {
                float a0, a1;
                float b0, b1;

                a0 = src_a0[m * dim_N];
                a1 = src_a0[m * dim_N + 1];
                b0 = src_b0[m * dim_P];
                b1 = src_b0[m * dim_P + 1];

                sum00 += a0 * b0;
                sum01 += a0 * b1;
                sum10 += a1 * b0;
                sum11 += a1 * b1;
            }

            dst[n * dim_P + p] = sum00;
            dst[n * dim_P + (p + 1)] = sum01;
            dst[(n + 1) * dim_P + p] = sum10;
            dst[(n + 1) * dim_P + (p + 1)] = sum11;
        }

        if (n < dim_N) {    /* odd dim_N: last column of A, 1x2 block */
            const play_fmt_t *src_a0;
            float sum0, sum1;

            src_a0 = &src_a[n];
            sum0 = 0;
            sum1 = 0;

            for (m = 0; m < dim_M; m++) {
                float a0;

                a0 = src_a0[m * dim_N];
                sum0 += a0 * src_b0[m * dim_P];
                sum1 += a0 * src_b0[m * dim_P + 1];
            }

            dst[n * dim_P + p] = sum0;
            dst[n * dim_P + (p + 1)] = sum1;
        }
    }

    if (p < col_end) {      /* odd number of columns for this core: last column of B, 2x1 blocks then 1x1 */
        const play_fmt_t *src_b0;

        src_b0 = &src_b[p];

        for (n = 0; (n + 1) < dim_N; n += 2) {
            const play_fmt_t *src_a0;
            float sum0, sum1;

            src_a0 = &src_a[n];
            sum0 = 0;
            sum1 = 0;

            for (m = 0; m < dim_M; m++) {
                float b0;

                b0 = src_b0[m * dim_P];
                sum0 += src_a0[m * dim_N] * b0;
                sum1 += src_a0[m * dim_N + 1] * b0;
            }

            dst[n * dim_P + p] = sum0;
            dst[(n + 1) * dim_P + p] = sum1;
        }

        if (n < dim_N) {
            float sum0;
            sum0 = 0;
            for (m = 0; m < dim_M; m++)
                sum0 += src_a[m * dim_N + n] * src_b0[m * dim_P];

            dst[n * dim_P + p] = sum0;
        }
    }

#if NUM_CORES > 1
    cl_eu_team_barrier();
#endif
}

int matrix_mul_trans_A_magia_cluster_task(void *params)
{
    cl_eu_team_fork(NUM_CORES, matrix_mul_trans_A_magia_cluster, params);

    return 0;
}
