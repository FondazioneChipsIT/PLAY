#include "tile.h"

#include "linalg_svd_lsv_params.h"

static void linalg_svd_lsv_magia_cluster(void *arg)
{
    volatile linalg_svd_lsv_params_t *params;
    const float *src;
    float *mat_V;
    float *vec_S;
    float *dst;
    int dim_M;
    int dim_N;

    const float ONE_f = 1;
    const float EPSILON = 1e-12;

    int tot_ops_M;
    int rem_ops_M;
    int tot_ops_N;
    int rem_ops_N;
    int k, m, n;
    float sum1;
    float sum2;
    int block;
    int start;
    int left;
    int end;
    int id;
    int op;

    params = arg;
    src = params->src;
    mat_V = params->mat_V;
    vec_S = params->vec_S;
    dst = params->dst;
    dim_M = params->dim_M;
    dim_N = params->dim_N;

    id = cl_core_id();
    block = dim_N / NUM_CORES;
    left = dim_N % NUM_CORES;
    start = id * block + (id < left ? id : left);
    end = start + block + (id < left ? 1 : 0);

    tot_ops_M = dim_M / 2;
    rem_ops_M = dim_M % 2;
    tot_ops_N = dim_N / 2;
    rem_ops_N = dim_N % 2;

    k = start;
    do {
        float s, s_inv;
        s = vec_S[k];

        if (s < EPSILON) {
            op = 0;
            m = 0;
            do {
                dst[m * dim_N + k] = 0;
                dst[(m + 1) * dim_N + k] = 0;

                m +=  2;
                op++;
            } while (op < tot_ops_M);

            if (rem_ops_M)
                dst[(dim_M - 1) * dim_N + k] = 0;

            k++;
            continue;
        } else {
            s_inv = ONE_f / s;
        }

        m = 0;
        do {
            sum1 = 0;
            sum2 = 0;

            n = 0;
            op = 0;
            do {
                float src1, src2;
                float v1, v2;

                src1 = src[m * dim_N + n];
                src2 = src[m * dim_N + (n + 1)];
                v1 = mat_V[n * dim_N + k];
                v2 = mat_V[(n + 1) * dim_N + k];

                sum1 += src1 * v1;
                sum2 += src2 * v2;

                n += 2;
                op++;
            } while (op < tot_ops_N);

            if (rem_ops_N)
                sum1 += src[m * dim_N + (dim_N - 1)] * mat_V[(dim_N - 1) * dim_N + k];

            dst[m * dim_N + k] = (sum1 + sum2) * s_inv;
            m++;
        } while (m < dim_M);

        k++;
    } while (k < end);

#if NUM_CORES > 1
    cl_eu_team_barrier();
#endif
}

int linalg_svd_lsv_magia_cluster_task(void *params)
{
    cl_eu_team_fork(NUM_CORES, linalg_svd_lsv_magia_cluster, params);

    return 0;
}
