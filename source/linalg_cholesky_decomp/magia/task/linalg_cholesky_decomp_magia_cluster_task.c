#include "tile.h"

#include <math.h>

#include "linalg_cholesky_decomp_params.h"

static inline void barrier()
{
#if NUM_CORES > 1
    cl_eu_team_barrier();
#endif
}

static void linalg_cholesky_decomp_magia_cluster(void *arg)
{
    volatile linalg_cholesky_decomp_params_t *params;
    const float *src;
    float *dst;
    int dim;

    float sum1;
    float sum2;
    int m, n, k;
    int num_ops;
    int rem_ops;
    int block;
    int start;
    int left;
    int end;
    int id;
    int op;

    params = arg;
    src = params->src;
    dst = params->dst;
    dim = params->dim;

    id = cl_core_id();

    for (m = 0; m < dim; m++) {
        int idx_mm;

        idx_mm = m * dim + m;
        sum1 = 0;
        sum2 = 0;

        block = m / NUM_CORES;
        left = m % NUM_CORES;
        start = id * block + (id < left ? id : left);
        end = start + block + (id < left ? 1 : 0);
        num_ops = (end - start) / 2;
        rem_ops = (end - start) % 2;
        n = start;

        for (op = 0; op < num_ops; op++) {
            int idx1, idx2;
            float dst1, dst2;

            idx1 = m * dim + n;
            idx2 = m * dim + (n + 1);
            dst1 = dst[idx1];
            dst2 = dst[idx2];

            sum1 += dst1 * dst1;
            sum2 += dst2 * dst2;
            n += 2;
        }

        if (rem_ops)
            sum1 += dst[m * dim + (end - 1)] * dst[m * dim + (end - 1)];

        params->sum1[id] = sum1;
        params->sum2[id] = sum2;

        barrier();

        if (id == 0) {
            float sum = 0;

            for (int i = 0; i < NUM_CORES; i++)
                sum += params->sum1[i] + params->sum2[i];

            dst[idx_mm] = sqrtf(src[idx_mm] - sum);
        }   /* id 0 */

        barrier();

        float dst_mm_inv = 1.0f / dst[idx_mm];
        block = (dim - (m + 1)) / NUM_CORES;
        left = (dim - (m + 1)) % NUM_CORES;
        start = id * block + (id < left ? id : left) + (m + 1);
        end = start + block + (id < left ? 1 : 0);
        num_ops = (end - start) / 2;
        rem_ops = (end - start) % 2;
        n = start;

        for (op = 0; op < num_ops; op++) {
            float sum1 = 0;
            float sum2 = 0;

            for (k = 0; k < m; k++) {
                int idx_nk1, idx_nk2, idx_mk;
                float dst1, dst2, dst_mk;

                idx_mk = m * dim + k;
                idx_nk1 = n * dim + k;
                idx_nk2 = (n + 1) * dim + k;

                dst_mk = dst[idx_mk];
                dst1 = dst[idx_nk1];
                dst2 = dst[idx_nk2];

                sum1 += dst1 * dst_mk;
                sum2 += dst2 * dst_mk;
            }

            float src_nm1, src_nm2;
            int idx_nm1, idx_nm2;

            idx_nm1 = n * dim + m;
            idx_nm2 = (n + 1) * dim + m;
            src_nm1 = src[idx_nm1];
            src_nm2 = src[idx_nm2];

            dst[idx_nm1] = dst_mm_inv * (src_nm1 - sum1);
            dst[idx_nm2] = dst_mm_inv * (src_nm2 - sum2);

            n += 2;
        }

        if (rem_ops) {
            float sum = 0;
            for (k = 0; k < m; k++) {
                sum += dst[(end - 1) * dim + k] * dst[m * dim + k];
            }
            dst[(end - 1) * dim + m] = dst_mm_inv * (src[(end - 1) * dim + m] - sum);
        }

        barrier();
    }
}

int linalg_cholesky_decomp_magia_cluster_task(void *params)
{
    cl_eu_team_fork(NUM_CORES, linalg_cholesky_decomp_magia_cluster, params);

    return 0;
}
