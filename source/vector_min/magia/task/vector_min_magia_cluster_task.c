#include "tile.h"

#include "play.h"

#include "vector_min_params.h"

static void vector_min_magia_cluster(void *arg)
{
    volatile vector_min_params_t *params;
    const play_fmt_t * restrict src;
    volatile play_fmt_t *local_min;
    play_fmt_t * restrict min;
    int core_has_leftovers;
    play_fmt_t min_tmp1;
    play_fmt_t min_tmp2;
    int len;
    int id;
    int i;

    params = arg;
    src = params->src;
    min = params->min;
    len = params->len;
    local_min = params->local_min;

    id = cl_core_id();
    core_has_leftovers = (len % 2) & (id == (len / 2) % NUM_CORES);
    min_tmp1 = src[0];
    min_tmp2 = src[0];

    UNROLL_VEC(2)
    for (i = 2 * id; (i + 1) < len; i += 2 * NUM_CORES) {
        int idx1, idx2;
        play_fmt_t src1, src2;

        idx1 = i;
        idx2 = i + 1;
        src1 = src[idx1];
        src2 = src[idx2];

        min_tmp1 = src1 < min_tmp1 ? src1 : min_tmp1;
        min_tmp2 = src2 < min_tmp2 ? src2 : min_tmp2;
    }

    if (core_has_leftovers)
        min_tmp1 = src[len - 1] < min_tmp1 ? src[len - 1] : min_tmp1;

    local_min[id] = min_tmp1 < min_tmp2 ? min_tmp1 : min_tmp2;

#if NUM_CORES > 1
    cl_eu_team_barrier();
#endif

    if (id == 0) {
        min_tmp1 = local_min[0];
        for (i = 1; i < NUM_CORES; i++)
            min_tmp1 = local_min[i] < min_tmp1 ? local_min[i] : min_tmp1;
        *min = min_tmp1;
    }

#if NUM_CORES > 1
    cl_eu_team_barrier();
#endif
}

int vector_min_magia_cluster_task(void *params)
{
    cl_eu_team_fork(NUM_CORES, vector_min_magia_cluster, params);

    return 0;
}
