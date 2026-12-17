#include "tile.h"

#include "matrix_set_all_params.h"

static void matrix_set_all_magia_cluster(void *arg)
{
    volatile matrix_set_all_params_t *params;
    float *mat;
    float val;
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
    mat = params->mat;
    val = params->val;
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
            mat[m * dim_N + n] = val;
            mat[m * dim_N + (n + 1)] = val;

            n += 2;
            ops++;
        } while (ops < num_ops);
        m++;
    } while (m < row_end);

    if (rem_ops) {
        m = row_start;
        do {
            mat[m * dim_N + (dim_N - 1)] = val;
            m++;
        } while (m < row_end);
    }

#if NUM_CORES > 1
    cl_eu_team_barrier();
#endif
}

int matrix_set_all_magia_cluster_task(void *params)
{
    cl_eu_team_fork(NUM_CORES, matrix_set_all_magia_cluster, params);

    return 0;
}
