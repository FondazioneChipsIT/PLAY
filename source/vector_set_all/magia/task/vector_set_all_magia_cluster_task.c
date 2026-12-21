#include "tile.h"

#include "play.h"

#include "vector_set_all_params.h"

static void vector_set_all_magia_cluster(void *arg)
{
    volatile vector_set_all_params_t *params;
    play_fmt_t * restrict vec;
    int core_has_leftovers;
    play_fmt_t val;
    int len;
    int id;
    int i;

    params = arg;
    vec = params->vec;
    val = params->val;
    len = params->len;

    id = cl_core_id();
    core_has_leftovers = (len % 2) & (id == (len / 2) % NUM_CORES);

    UNROLL_VEC(2)
    for (i = 2 * id; (i + 1) < len; i += 2 * NUM_CORES) {
        int idx1, idx2;

        idx1 = i;
        idx2 = i + 1;
        vec[idx1] = val;
        vec[idx2] = val;
    }

    if (core_has_leftovers)
        vec[len - 1] = val;

#if NUM_CORES > 1
    cl_eu_team_barrier();
#endif
}

int vector_set_all_magia_cluster_task(void *params)
{
    cl_eu_team_fork(NUM_CORES, vector_set_all_magia_cluster, params);

    return 0;
}
