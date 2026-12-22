#include "tile.h"

#include <math.h>

#include "linalg_cholesky_decomp_params.h"

static const float ONE_f = 1.0f;

static void linalg_cholesky_decomp_magia_cluster(void *arg)
{
    volatile linalg_cholesky_decomp_params_t *params;
    const play_fmt_t *src;
    play_fmt_t *dst;
    int dim;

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

    params = arg;
    src = params->src;
    dst = params->dst;
    dim = params->dim;

    id = cl_core_id();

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
        cl_eu_team_barrier();
#endif
    }
}

int linalg_cholesky_decomp_magia_cluster_task(void *params)
{
    cl_eu_team_fork(NUM_CORES, linalg_cholesky_decomp_magia_cluster, params);

    return 0;
}
