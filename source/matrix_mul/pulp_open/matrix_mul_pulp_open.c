#include "internal/arch_interface.h"
#include "play.h"

#include "pmsis.h"

#ifdef  CLUSTER

#ifdef PLAY_PACKED

static int matrix_mul_pulp_open_cluster(const play_fmt_t * restrict src_a, const play_fmt_t * restrict src_b, play_fmt_t * restrict dst, const int dim_M, const int dim_N, const int dim_P)
{
    play_fmt_packed_t sum_packed1;
    play_fmt_packed_t sum_packed2;
    play_fmt_packed_t a_packed1;
    play_fmt_packed_t a_packed2;
    play_fmt_t sum1;
    play_fmt_t sum2;
    int row_start;
    int row_end;
    int block;
    int left;
    int id;
    int m, n, p;

    id = pi_core_id();
    block = dim_M / NUM_CORES;
    left = dim_M % NUM_CORES;
    row_start = id * block + (id < left ? id : left);
    row_end = row_start + block + (id < left ? 1 : 0);

    for (m = row_start; m < row_end; m++) {
        const play_fmt_t *src_a0;

        src_a0 = &src_a[m * dim_N];

        for (p = 0; (p + 1) < dim_P; p += 2) {
            const play_fmt_t *src_b0;

            src_b0 = &src_b[p];     /* src_b[n][p], src_b[n][p + 1] */
            sum_packed1[0] = 0;
            sum_packed1[1] = 0;
            sum_packed2[0] = 0;
            sum_packed2[1] = 0;

            for (n = 0; (n + 1) < dim_N; n += 2) {
                a_packed1[0] = src_a0[n];
                a_packed1[1] = a_packed1[0];
                a_packed2[0] = src_a0[n + 1];
                a_packed2[1] = a_packed2[0];

                sum_packed1 += a_packed1 * *(const play_fmt_packed_t *) &src_b0[0];
                sum_packed2 += a_packed2 * *(const play_fmt_packed_t *) &src_b0[dim_P];
                src_b0 += 2 * dim_P;
            }

            if (n < dim_N) {
                a_packed1[0] = src_a0[n];
                a_packed1[1] = a_packed1[0];
                sum_packed1 += a_packed1 * *(const play_fmt_packed_t *) &src_b0[0];
            }

            *(play_fmt_packed_t *) &dst[m * dim_P + p] = sum_packed1 + sum_packed2;
        }

        if (p < dim_P) {    /* odd dim_P: last column */
            sum1 = 0;
            sum2 = 0;

            for (n = 0; (n + 1) < dim_N; n += 2) {
                sum1 += src_a0[n] * src_b[n * dim_P + p];
                sum2 += src_a0[n + 1] * src_b[(n + 1) * dim_P + p];
            }

            if (n < dim_N)
                sum1 += src_a0[n] * src_b[n * dim_P + p];

            dst[m * dim_P + p] = sum1 + sum2;
        }
    }

#if NUM_CORES > 1
    pi_cl_team_barrier();
#endif

    return 0;
}

#else   /* PLAY_PACKED */

static int matrix_mul_pulp_open_cluster(const play_fmt_t * restrict src_a, const play_fmt_t * restrict src_b, play_fmt_t * restrict dst, const int dim_M, const int dim_N, const int dim_P)
{
    int row_start;
    int rows_pair;
    int cols_pair;
    int row_end;
    int block;
    int left;
    int id;
    int m, n, p;

    id = pi_core_id();
    block = dim_M / NUM_CORES;
    left = dim_M % NUM_CORES;
    row_start = id * block + (id < left ? id : left);
    row_end = row_start + block + (id < left ? 1 : 0);
    rows_pair = row_start + ((row_end - row_start) & ~1);
    cols_pair = dim_P & ~1;

    for (m = row_start; m < rows_pair; m += 2) {
        const play_fmt_t *src_a0;
        const play_fmt_t *src_a1;

        src_a0 = &src_a[m * dim_N];
        src_a1 = &src_a[(m + 1) * dim_N];

        for (p = 0; p < cols_pair; p += 2) {
            const play_fmt_t *src_b0;
            float sum00, sum01;
            float sum10, sum11;

            src_b0 = &src_b[p];
            sum00 = 0;
            sum01 = 0;
            sum10 = 0;
            sum11 = 0;

            for (n = 0; n < dim_N; n++) {
                float a0, a1;
                float b0, b1;

                a0 = src_a0[n];
                a1 = src_a1[n];
                b0 = src_b0[n * dim_P];
                b1 = src_b0[n * dim_P + 1];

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

        if (p < dim_P) {    /* odd dim_P: last column, 2x1 block */
            const play_fmt_t *src_b0;
            float sum0, sum1;

            src_b0 = &src_b[p];
            sum0 = 0;
            sum1 = 0;

            for (n = 0; n < dim_N; n++) {
                float b0;

                b0 = src_b0[n * dim_P];
                sum0 += src_a0[n] * b0;
                sum1 += src_a1[n] * b0;
            }

            dst[m * dim_P + p] = sum0;
            dst[(m + 1) * dim_P + p] = sum1;
        }
    }

    if (m < row_end) {      /* odd number of rows for this core: last row, 1x2 blocks then 1x1 */
        const play_fmt_t *src_a0;

        src_a0 = &src_a[m * dim_N];

        for (p = 0; p < cols_pair; p += 2) {
            const play_fmt_t *src_b0;
            float sum0, sum1;

            src_b0 = &src_b[p];
            sum0 = 0;
            sum1 = 0;

            for (n = 0; n < dim_N; n++) {
                float a0;

                a0 = src_a0[n];
                sum0 += a0 * src_b0[n * dim_P];
                sum1 += a0 * src_b0[n * dim_P + 1];
            }

            dst[m * dim_P + p] = sum0;
            dst[m * dim_P + (p + 1)] = sum1;
        }

        if (p < dim_P) {
            float sum0;
            sum0 = 0;
            for (n = 0; n < dim_N; n++)
                sum0 += src_a0[n] * src_b[n * dim_P + p];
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

static int matrix_mul_pulp_open_fc(const play_fmt_t * restrict src_a, const play_fmt_t * restrict src_b, play_fmt_t * restrict dst, const int dim_M, const int dim_N, const int dim_P)
{
    float sum;

    for (int m = 0; m < dim_M; m++) {
        for (int p = 0; p < dim_P; p++) {
            sum = 0;
            for (int n = 0; n < dim_N; n++)
                sum += src_a[m * dim_N + n] * src_b[n * dim_P + p];
            dst[m * dim_P + p] = sum;
        }
    }

    return 0;
}

#endif  /* CLUSTER */


int matrix_mul_impl(const play_fmt_t * restrict src_a, const play_fmt_t * restrict src_b, play_fmt_t * restrict dst, const int dim_M, const int dim_N, const int dim_P)
{
    int ret;

#ifdef CLUSTER
    ret = matrix_mul_pulp_open_cluster(src_a, src_b, dst, dim_M, dim_N, dim_P);
#else
    ret = matrix_mul_pulp_open_fc(src_a, src_b, dst, dim_M, dim_N, dim_P);
#endif

    return ret;
}
