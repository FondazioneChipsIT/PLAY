#include "tile.h"

#include "matrix_trans_params.h"

static void matrix_trans_magia_cluster(void *arg)
{
    volatile matrix_trans_params_t *params;
    const float *src;
    float *dst;
    int dim_M;
    int dim_N;

    int col_start;
    int col_end;
    int num_ops;
    int rem_ops;
    int block;
    int left;
    int m, n;
    int ops;
    int id;

    params = arg;
    src = params->src;
    dst = params->dst;
    dim_M = params->dim_M;
    dim_N = params->dim_N;

    id = cl_core_id();
    block = dim_N / NUM_CORES;
    left = dim_N % NUM_CORES;
    col_start = id * block + (id < left ? id : left);
    col_end = col_start + block + (id < left ? 1 : 0);
    num_ops = dim_M / 2;
    rem_ops = dim_M % 2;

    n = col_start;
    do {
        m = 0;
        ops = 0;
        do {
            float src1, src2;

            src1 = src[m * dim_N + n];
            src2 = src[(m + 1) * dim_N + n];
            dst[n * dim_M + m] = src1;
            dst[n * dim_M + (m + 1)] = src2;

            m += 2;
            ops ++;
        } while (ops < num_ops);
        n++;
    } while (n < col_end);

    if (rem_ops) {
        n = col_start;
        do {
            dst[n * dim_M + (dim_M - 1)] = src[(dim_M - 1) * dim_N + n];
            n++;
        } while (n < col_end);
    }

#if NUM_CORES > 1
    cl_eu_team_barrier();
#endif
}

int matrix_trans_magia_cluster_task(void *params)
{
    cl_eu_team_fork(NUM_CORES, matrix_trans_magia_cluster, params);

    return 0;
}
