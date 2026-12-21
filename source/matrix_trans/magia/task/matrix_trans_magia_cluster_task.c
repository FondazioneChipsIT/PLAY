#include "tile.h"

#include "play.h"

#include "matrix_trans_params.h"

static void matrix_trans_magia_cluster(void *arg)
{
    volatile matrix_trans_params_t *params;
    const play_fmt_t * restrict src;
    play_fmt_t * restrict dst;
    int col_start;
    int num_ops;
    int col_end;
    int dim_M;
    int dim_N;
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
    num_ops = dim_M / 2;
    block = dim_N / NUM_CORES;
    left = dim_N % NUM_CORES;
    col_start = id * block + (id < left ? id : left);
    col_end = col_start + block + (id < left ? 1 : 0);

    for (n = col_start; n < col_end; n++) {
        m = 0;
        for (ops = 0; ops < num_ops; ops++) {
            int idx1, idx2;
            play_fmt_t src1, src2;

            idx1 = m * dim_N + n;
            idx2 = (m + 1) * dim_N + n;
            src1 = src[idx1];
            src2 = src[idx2];

            dst[n * dim_M + m] = src1;
            dst[n * dim_M + (m + 1)] = src2;
            m += 2;
        }
    }

    if (dim_M % 2) {
        for (n = col_start; n < col_end; n++)
            dst[n * dim_M + (dim_M - 1)] = src[(dim_M - 1) * dim_N + n];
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
