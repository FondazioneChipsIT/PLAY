#include "tile.h"

#include "play.h"

#include "matrix_memcpy_params.h"

static void matrix_memcpy_magia_cluster(void *arg)
{
    volatile matrix_memcpy_params_t *params;
    const play_fmt_t * restrict src;
    play_fmt_t * restrict dst;
    int core_has_leftovers;
    int dim_M;
    int dim_N;
    int len;
    int id;
    int i;

    params = arg;
    src = params->src;
    dst = params->dst;
    dim_M = params->dim_M;
    dim_N = params->dim_N;

    id = cl_core_id();
    len = dim_M * dim_N;
    core_has_leftovers = (len % 2) & (id == (len / 2) % NUM_CORES);

    UNROLL_VEC(2)
    for (i = 2 * id; (i + 1) < len; i += 2 * NUM_CORES) {
        int idx1, idx2;
        play_fmt_t src1, src2;

        idx1 = i;
        idx2 = i + 1;
        src1 = src[idx1];
        src2 = src[idx2];

        dst[idx1] = src1;
        dst[idx2] = src2;
    }

    if (core_has_leftovers)
        dst[len - 1] = src[len - 1];

#if NUM_CORES > 1
    cl_eu_team_barrier();
#endif
}

int matrix_memcpy_magia_cluster_task(void *params)
{
    cl_eu_team_fork(NUM_CORES, matrix_memcpy_magia_cluster, params);

    return 0;
}
