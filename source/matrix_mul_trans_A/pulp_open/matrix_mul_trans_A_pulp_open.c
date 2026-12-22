#include "internal/arch_interface.h"
#include "play.h"

#include "pmsis.h"

#ifdef  CLUSTER

#ifdef PLAY_PACKED

static int matrix_mul_trans_A_pulp_open_cluster(const play_fmt_t * restrict src_a, const play_fmt_t * restrict src_b, play_fmt_t * restrict dst, const int dim_M, const int dim_N, const int dim_P)
{
    play_fmt_packed_t sum_packed1;
    play_fmt_packed_t sum_packed2;
    play_fmt_packed_t a_packed1;
    play_fmt_packed_t a_packed2;
    int core_has_leftovers;
    play_fmt_t sum1;
    play_fmt_t sum2;
    int pair_start;
    int col_pairs;
    int pair_end;
    int block;
    int left;
    int id;
    int m, n, p, j;

    id = pi_core_id();
    col_pairs = dim_P / 2;
    block = col_pairs / NUM_CORES;
    left = col_pairs % NUM_CORES;
    pair_start = id * block + (id < left ? id : left);
    pair_end = pair_start + block + (id < left ? 1 : 0);
    core_has_leftovers = (dim_P % 2) & (id == col_pairs % NUM_CORES);

    for (j = pair_start; j < pair_end; j++) {
        p = 2 * j;
        for (n = 0; n < dim_N; n++) {
            const play_fmt_t *src_a0;
            const play_fmt_t *src_b0;

            src_a0 = &src_a[n];     /* src_a[m][n]                  */
            src_b0 = &src_b[p];     /* src_b[m][p], src_b[m][p + 1] */
            sum_packed1[0] = 0;
            sum_packed1[1] = 0;
            sum_packed2[0] = 0;
            sum_packed2[1] = 0;

            for (m = 0; (m + 1) < dim_M; m += 2) {
                a_packed1[0] = src_a0[0];
                a_packed1[1] = a_packed1[0];
                a_packed2[0] = src_a0[dim_N];
                a_packed2[1] = a_packed2[0];
                src_a0 += 2 * dim_N;

                sum_packed1 += a_packed1 * *(const play_fmt_packed_t *) &src_b0[0];
                sum_packed2 += a_packed2 * *(const play_fmt_packed_t *) &src_b0[dim_P];
                src_b0 += 2 * dim_P;
            }

            if (m < dim_M) {
                a_packed1[0] = src_a0[0];
                a_packed1[1] = a_packed1[0];
                sum_packed1 += a_packed1 * *(const play_fmt_packed_t *) &src_b0[0];
            }

            *(play_fmt_packed_t *) &dst[n * dim_P + p] = sum_packed1 + sum_packed2;
        }
    }

    if (core_has_leftovers) {   /* odd dim_P: last column of B */
        p = dim_P - 1;

        for (n = 0; n < dim_N; n++) {
            sum1 = 0;
            sum2 = 0;

            for (m = 0; (m + 1) < dim_M; m += 2) {
                sum1 += src_a[m * dim_N + n] * src_b[m * dim_P + p];
                sum2 += src_a[(m + 1) * dim_N + n] * src_b[(m + 1) * dim_P + p];
            }

            if (m < dim_M)
                sum1 += src_a[m * dim_N + n] * src_b[m * dim_P + p];

            dst[n * dim_P + p] = sum1 + sum2;
        }
    }

#if NUM_CORES > 1
    pi_cl_team_barrier();
#endif

    return 0;
}

#else   /* PLAY_PACKED */

static int matrix_mul_trans_A_pulp_open_cluster(const play_fmt_t * restrict src_a, const play_fmt_t * restrict src_b, play_fmt_t * restrict dst, const int dim_M, const int dim_N, const int dim_P)
{
    int cols_pair;
    int col_start;
    int col_end;
    int block;
    int left;
    int id;
    int m, n, p;

    id = pi_core_id();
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
    pi_cl_team_barrier();
#endif

    return 0;
}

#endif  /* PLAY_PACKED */

#else   /* CLUSTER */

static int matrix_mul_trans_A_pulp_open_fc(const play_fmt_t * restrict src_a, const play_fmt_t * restrict src_b, play_fmt_t * restrict dst, const int dim_M, const int dim_N, const int dim_P)
{
    float sum;

    for (int n = 0; n < dim_N; n++) {
        for (int p = 0; p < dim_P; p++) {
            sum = 0;
            for (int m = 0; m < dim_M; m++)
                sum += src_a[m * dim_N + n] * src_b[m * dim_P + p];
            dst[n * dim_P + p] = sum;
        }
    }

    return 0;
}

#endif  /* CLUSTER */

int matrix_mul_trans_A_impl(const play_fmt_t * restrict src_a, const play_fmt_t * restrict src_b, play_fmt_t * restrict dst, const int dim_M, const int dim_N, const int dim_P)
{
    int ret;

#ifdef CLUSTER
    ret = matrix_mul_trans_A_pulp_open_cluster(src_a, src_b, dst, dim_M, dim_N, dim_P);
#else
    ret = matrix_mul_trans_A_pulp_open_fc(src_a, src_b, dst, dim_M, dim_N, dim_P);
#endif

    return ret;
}
