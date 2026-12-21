#include "tile.h"

#include "play.h"

#include "matrix_set_all_params.h"

static void matrix_set_all_magia_cluster(void *arg)
{
    volatile matrix_set_all_params_t *params;
    play_fmt_t * restrict mat;
    int core_has_leftovers;
    play_fmt_t val;
    int dim_M;
    int dim_N;
    int len;
    int id;
    int i;

    params = arg;
    mat = params->mat;
    val = params->val;
    dim_M = params->dim_M;
    dim_N = params->dim_N;

    id = cl_core_id();
    len = dim_M * dim_N;
    core_has_leftovers = (len % 2) & (id == (len / 2) % NUM_CORES);

    UNROLL(2)
    for (i = 2 * id; (i + 1) < len; i += 2 * NUM_CORES) {
        int idx1, idx2;

        idx1 = i;
        idx2 = i + 1;
        mat[idx1] = val;
        mat[idx2] = val;
    }

    if (core_has_leftovers)
        mat[len - 1] = val;

#if NUM_CORES > 1
    cl_eu_team_barrier();
#endif
}

int matrix_set_all_magia_cluster_task(void *params)
{
    cl_eu_team_fork(NUM_CORES, matrix_set_all_magia_cluster, params);

    return 0;
}
