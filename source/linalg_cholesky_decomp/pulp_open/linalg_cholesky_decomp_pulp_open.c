#include "internal/arch_interface.h"
#include "play.h"

#include <math.h>

#include "pmsis.h"


#ifdef  CLUSTER

static PI_L1 float ONE_f = 1.0f;

#ifdef PLAY_PACKED

static int linalg_cholesky_decomp_pulp_open_cluster(const play_fmt_t * restrict src, play_fmt_t * restrict dst, const int dim)
{
    const play_fmt_packed_t *dst_packed_m;
    play_fmt_packed_t sum_packed1;
    play_fmt_packed_t sum_packed2;
    const play_fmt_t *dst_m;
    play_fmt_t dst_mm_inv;
    play_fmt_t dst_mm;
    play_fmt_t sum1;
    play_fmt_t sum2;
    int num_ops;
    int rem_ops;
    int pairs;
    int block;
    int start;
    int left;
    int end;
    int id;
    int op;
    int m, n, j;

    id = pi_core_id();

    for (m = 0; m < dim; m++) {
        int idx_mm;

        idx_mm = m * dim + m;
        dst_m = &dst[m * dim];
        dst_packed_m = (const play_fmt_packed_t *) dst_m;
        pairs = m / 2;

        /* every core computes the diagonal element on its own: row m up to
         * column m - 1 is complete since the previous iteration, core 0 stores it */
        sum_packed1[0] = 0;
        sum_packed1[1] = 0;
        sum_packed2[0] = 0;
        sum_packed2[1] = 0;
        num_ops = m / 4;
        for (op = 0; op < num_ops; op++) {
            sum_packed1 += dst_packed_m[2 * op] * dst_packed_m[2 * op];
            sum_packed2 += dst_packed_m[2 * op + 1] * dst_packed_m[2 * op + 1];
        }
        sum1 = sum_packed1[0] + sum_packed1[1] + sum_packed2[0] + sum_packed2[1];
        for (n = m - (m % 4); n < m; n++)
            sum1 += dst_m[n] * dst_m[n];

        dst_mm = sqrtf(src[idx_mm] - sum1);
        dst_mm_inv = ONE_f / dst_mm;
        if (id == 0)
            dst[idx_mm] = dst_mm;

        block = (dim - (m + 1)) / NUM_CORES;
        left = (dim - (m + 1)) % NUM_CORES;
        start = id * block + (id < left ? id : left) + (m + 1);
        end = start + block + (id < left ? 1 : 0);
        num_ops = (end - start) / 2;
        rem_ops = (end - start) % 2;
        n = start;

        for (op = 0; op < num_ops; op++) {
            const play_fmt_packed_t *dst_packed_n1;
            const play_fmt_packed_t *dst_packed_n2;

            dst_packed_n1 = (const play_fmt_packed_t *) &dst[n * dim];
            dst_packed_n2 = (const play_fmt_packed_t *) &dst[(n + 1) * dim];
            sum_packed1[0] = 0;
            sum_packed1[1] = 0;
            sum_packed2[0] = 0;
            sum_packed2[1] = 0;
            for (j = 0; j < pairs; j++) {
                play_fmt_packed_t dst_packed_mk;

                dst_packed_mk = dst_packed_m[j];
                sum_packed1 += dst_packed_n1[j] * dst_packed_mk;
                sum_packed2 += dst_packed_n2[j] * dst_packed_mk;
            }
            sum1 = sum_packed1[0] + sum_packed1[1];
            sum2 = sum_packed2[0] + sum_packed2[1];
            if (m % 2) {
                sum1 += dst[n * dim + (m - 1)] * dst_m[m - 1];
                sum2 += dst[(n + 1) * dim + (m - 1)] * dst_m[m - 1];
            }

            dst[n * dim + m] = dst_mm_inv * (src[n * dim + m] - sum1);
            dst[(n + 1) * dim + m] = dst_mm_inv * (src[(n + 1) * dim + m] - sum2);

            n += 2;
        }

        if (rem_ops) {
            const play_fmt_packed_t *dst_packed_n;

            dst_packed_n = (const play_fmt_packed_t *) &dst[(end - 1) * dim];
            sum_packed1[0] = 0;
            sum_packed1[1] = 0;
            for (j = 0; j < pairs; j++)
                sum_packed1 += dst_packed_n[j] * dst_packed_m[j];
            sum1 = sum_packed1[0] + sum_packed1[1];
            if (m % 2)
                sum1 += dst[(end - 1) * dim + (m - 1)] * dst_m[m - 1];

            dst[(end - 1) * dim + m] = dst_mm_inv * (src[(end - 1) * dim + m] - sum1);
        }

#if NUM_CORES > 1
        pi_cl_team_barrier();
#endif
    }

    return 0;
}

#else   /* PLAY_PACKED */

static int linalg_cholesky_decomp_pulp_open_cluster(const play_fmt_t * restrict src, play_fmt_t * restrict dst, const int dim)
{
    const play_fmt_t *dst_m;
    float dst_mm_inv;
    float dst_mm;
    float sq1, sq2;
    int num_ops;
    int rem_ops;
    int block;
    int start;
    int left;
    int end;
    int id;
    int op;
    int m, n, k;

    id = pi_core_id();

    for (m = 0; m < dim; m++) {
        int idx_mm;

        idx_mm = m * dim + m;
        dst_m = &dst[m * dim];

        /* every core computes the diagonal element on its own: row m up to
         * column m - 1 is complete since the previous iteration, core 0 stores it */
        sq1 = 0;
        sq2 = 0;
        num_ops = m / 2;
        for (op = 0; op < num_ops; op++) {
            float dst_mk1, dst_mk2;

            dst_mk1 = dst_m[2 * op];
            dst_mk2 = dst_m[2 * op + 1];
            sq1 += dst_mk1 * dst_mk1;
            sq2 += dst_mk2 * dst_mk2;
        }
        if (m % 2)
            sq1 += dst_m[m - 1] * dst_m[m - 1];

        dst_mm = sqrtf(src[idx_mm] - (sq1 + sq2));
        dst_mm_inv = ONE_f / dst_mm;
        if (id == 0)
            dst[idx_mm] = dst_mm;

        block = (dim - (m + 1)) / NUM_CORES;
        left = (dim - (m + 1)) % NUM_CORES;
        start = id * block + (id < left ? id : left) + (m + 1);
        end = start + block + (id < left ? 1 : 0);
        num_ops = (end - start) / 2;
        rem_ops = (end - start) % 2;
        n = start;

        for (op = 0; op < num_ops; op++) {
            const play_fmt_t *dst_n1;
            const play_fmt_t *dst_n2;
            float sum1, sum2;

            dst_n1 = &dst[n * dim];
            dst_n2 = &dst[(n + 1) * dim];
            sum1 = 0;
            sum2 = 0;
            for (k = 0; k < m; k++) {
                float dst_nk1, dst_nk2;
                float dst_mk;

                dst_mk = dst_m[k];
                dst_nk1 = dst_n1[k];
                dst_nk2 = dst_n2[k];
                sum1 += dst_nk1 * dst_mk;
                sum2 += dst_nk2 * dst_mk;
            }

            dst[n * dim + m] = dst_mm_inv * (src[n * dim + m] - sum1);
            dst[(n + 1) * dim + m] = dst_mm_inv * (src[(n + 1) * dim + m] - sum2);

            n += 2;
        }

        if (rem_ops) {
            const play_fmt_t *dst_n;
            float sum;

            dst_n = &dst[(end - 1) * dim];
            sum = 0;
            for (k = 0; k < m; k++)
                sum += dst_n[k] * dst_m[k];

            dst[(end - 1) * dim + m] = dst_mm_inv * (src[(end - 1) * dim + m] - sum);
        }

#if NUM_CORES > 1
        pi_cl_team_barrier();
#endif
    }

    return 0;
}

#endif  /* PLAY_PACKED */

#else   /* CLUSTER */

static float ONE_f = 1.0f;

static int linalg_cholesky_decomp_pulp_open_fc(const play_fmt_t * restrict src, play_fmt_t * restrict dst,  const int dim)
{
    for (int m = 0; m < dim; m++) {
        float dst_mm_inv;
        float sum = 0;

        for (int n = 0; n < m; n++)
            sum += dst[m * dim + n] * dst[m * dim + n];
        dst[m * dim + m] = sqrtf(src[m * dim + m] - sum);
        dst_mm_inv = ONE_f / dst[m * dim + m];

        for (int n = (m + 1); n < dim; n++) {
            float sum = 0;
            for (int k = 0; k < m; k++) {
                sum += dst[n * dim + k] * dst[m * dim + k];
            }
            dst[n * dim + m] = dst_mm_inv * (src[n * dim + m] - sum);
        }
    }

    return 0;
}

#endif  /* CLUSTER */

int linalg_cholesky_decomp_impl(const play_fmt_t * restrict src, play_fmt_t * restrict dst, const int dim)
{
    int ret;

#ifdef  CLUSTER
    ret = linalg_cholesky_decomp_pulp_open_cluster(src, dst, dim);
#else   /* CLUSTER */
    ret = linalg_cholesky_decomp_pulp_open_fc(src, dst, dim);
#endif  /* CLUSTER */

    return ret;
}
