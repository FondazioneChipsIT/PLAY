#include "tile.h"

#include "matrix_memcpy_params.h"

static void matrix_memcpy_magia_cluster(void *arg)
{
    volatile matrix_memcpy_params_t *params;
    const float *src;
    float *dst;
    int dim_M;
    int dim_N;

    int row_start;
    int row_end;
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
    block = dim_M / NUM_CORES;
    left = dim_M % NUM_CORES;
    row_start = id * block + (id < left ? id : left);
    row_end = row_start + block + (id < left ? 1 : 0);
    num_ops = dim_N / 2;
    rem_ops = dim_N % 2;

    m = row_start;
    do {
        n = 0;
        ops = 0;
        do {
            int idx1, idx2;
            float src1, src2;

            idx1 = m * dim_N + n;
            idx2 = m * dim_N + (n + 1);
            src1 = src[idx1];
            src2 = src[idx2];

            dst[idx1] = src1;
            dst[idx2] = src2;
            n += 2;
            ops++;
        } while (ops < num_ops);
        m++;
    } while (m < row_end);

    if (rem_ops) {
        m = row_start;
        do {
            dst[m * dim_N + (dim_N - 1)] = src[m * dim_N + (dim_N - 1)];
            m++;
        } while (m < row_end);
    }

#if NUM_CORES > 1
    cl_eu_team_barrier();
#endif
}

int matrix_memcpy_magia_cluster_task(void *params)
{
    cl_eu_team_fork(NUM_CORES, matrix_memcpy_magia_cluster, params);

    return 0;
}
