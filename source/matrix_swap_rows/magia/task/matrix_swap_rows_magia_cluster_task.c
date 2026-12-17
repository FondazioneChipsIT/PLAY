#include "tile.h"

#include "matrix_swap_rows_params.h"

static void matrix_swap_rows_magia_cluster(void *arg)
{
    volatile matrix_swap_rows_params_t *params;
    float *mat;
    int row_a;
    int row_b;
    int dim_N;

    float tmp;
    int start;
    int block;
    int left;
    int end;
    int id;

    params = arg;
    mat = params->mat;
    row_a = params->row_a;
    row_b = params->row_b;
    dim_N = params->dim_N;

    id = cl_core_id();
    block = dim_N / NUM_CORES;
    left = dim_N % NUM_CORES;
    start = id * block + (id < left ? id : left);
    end = start + block + (id < left ? 1 : 0);

    for (int n = start; n < end; n++) {
        tmp = mat[row_a * dim_N + n];
        mat[row_a * dim_N + n] = mat[row_b * dim_N + n];
        mat[row_b * dim_N + n] = tmp;
    }

#if NUM_CORES > 1
    cl_eu_team_barrier();
#endif
}

int matrix_swap_rows_magia_cluster_task(void *params)
{
    cl_eu_team_fork(NUM_CORES, matrix_swap_rows_magia_cluster, params);

    return 0;
}
