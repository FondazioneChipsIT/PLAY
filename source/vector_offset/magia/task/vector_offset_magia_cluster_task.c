#include "tile.h"

#include "play.h"

#include "vector_offset_params.h"

static void vector_offset_magia_cluster(void *arg)
{
    volatile vector_offset_params_t *params;
    const play_fmt_t * restrict src;
    play_fmt_t * restrict dst;
    int core_has_leftovers;
    play_fmt_t offset;
    int len;
    int id;
    int i;

    params = arg;
    src = params->src;
    offset = params->offset;
    dst = params->dst;
    len = params->len;

    id = cl_core_id();
    core_has_leftovers = (len % 2) & (id == (len / 2) % NUM_CORES);

    UNROLL_VEC(2)
    for (i = 2 * id; (i + 1) < len; i += 2 * NUM_CORES) {
        int idx1, idx2;
        play_fmt_t src1, src2;

        idx1 = i;
        idx2 = i + 1;
        src1 = src[idx1];
        src2 = src[idx2];

        dst[idx1] = src1 + offset;
        dst[idx2] = src2 + offset;
    }

    if (core_has_leftovers)
        dst[len - 1] = src[len - 1] + offset;

#if NUM_CORES > 1
    cl_eu_team_barrier();
#endif
}

int vector_offset_magia_cluster_task(void *params)
{
    cl_eu_team_fork(NUM_CORES, vector_offset_magia_cluster, params);

    return 0;
}
