#include "internal/arch_interface.h"
#include "play.h"

#include "pmsis.h"

#ifdef  CLUSTER

#ifdef PLAY_PACKED

static int matrix_mul_trans_B_pulp_open_cluster(const play_fmt_t * restrict src_a, const play_fmt_t * restrict src_b, play_fmt_t * restrict dst, const int dim_M, const int dim_N, const int dim_P)
{
    const play_fmt_packed_t * restrict src_a_packed;
    const play_fmt_packed_t * restrict src_b_packed;
    play_fmt_packed_t sum_packed1;
    play_fmt_packed_t sum_packed2;
    int row_start;
    int num_pairs;
    int row_end;
    play_fmt_t sum;
    int block;
    int left;
    int id;
    int m, p, j;

    id = pi_core_id();
    block = dim_P / NUM_CORES;
    left = dim_P % NUM_CORES;
    row_start = id * block + (id < left ? id : left);
    row_end = row_start + block + (id < left ? 1 : 0);
    num_pairs = dim_N / 2;

    for (p = row_start; p < row_end; p++) {
        for (m = 0; m < dim_M; m++) {
            src_a_packed = (const play_fmt_packed_t *) &src_a[m * dim_N];
            src_b_packed = (const play_fmt_packed_t *) &src_b[p * dim_N];
            sum_packed1[0] = 0;
            sum_packed1[1] = 0;
            sum_packed2[0] = 0;
            sum_packed2[1] = 0;
            for (j = 0; (j + 1) < num_pairs; j += 2) {
                sum_packed1 += src_a_packed[j] * src_b_packed[j];
                sum_packed2 += src_a_packed[j + 1] * src_b_packed[j + 1];
            }
            if (j < num_pairs)
                sum_packed1 += src_a_packed[j] * src_b_packed[j];

            sum_packed1 += sum_packed2;
            sum = sum_packed1[0] + sum_packed1[1];
            if (dim_N % 2)
                sum += src_a[m * dim_N + (dim_N - 1)] * src_b[p * dim_N + (dim_N - 1)];
            dst[m * dim_P + p] = sum;
        }
    }

#if NUM_CORES > 1
    pi_cl_team_barrier();
#endif

    return 0;
}

#else   /* PLAY_PACKED */

static int matrix_mul_trans_B_pulp_open_cluster(const play_fmt_t * restrict src_a, const play_fmt_t * restrict src_b, play_fmt_t * restrict dst, const int dim_M, const int dim_N, const int dim_P)
{
    int row_start;
    int rows_pair;
    int row_end;
    int block;
    int left;
    int id;
    int m, n, p;

    id = pi_core_id();
    block = dim_P / NUM_CORES;
    left = dim_P % NUM_CORES;
    row_start = id * block + (id < left ? id : left);
    row_end = row_start + block + (id < left ? 1 : 0);
    /* 2x2 blocks of dst: every step over n loads two elements of A (rows m, m + 1) and two of B (rows p, p + 1)
     * and feeds four independent FMAs */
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
    pi_cl_team_barrier();
#endif

    return 0;
}

#endif  /* PLAY_PACKED */

#else   /* CLUSTER */

static int matrix_mul_trans_B_pulp_open_fc(const play_fmt_t * restrict src_a, const play_fmt_t * restrict src_b, play_fmt_t * restrict dst, const int dim_M, const int dim_N, const int dim_P)
{
    float sum;

    for (int m = 0; m < dim_M; m++) {
        for (int p = 0; p < dim_P; p++) {
            sum = 0;
            for (int n = 0; n < dim_N; n++)
                sum += src_a[m * dim_N + n] * src_b[p * dim_N + n];
            dst[m * dim_P + p] = sum;
        }
    }

    return 0;
}

#endif  /* CLUSTER */

int matrix_mul_trans_B_impl(const play_fmt_t * restrict src_a, const play_fmt_t * restrict src_b, play_fmt_t * restrict dst, const int dim_M, const int dim_N, const int dim_P)
{
    int ret;

#ifdef CLUSTER
    ret = matrix_mul_trans_B_pulp_open_cluster(src_a, src_b, dst, dim_M, dim_N, dim_P);
#else
    ret = matrix_mul_trans_B_pulp_open_fc(src_a, src_b, dst, dim_M, dim_N, dim_P);
#endif

    return ret;
}
