#include "tile.h"

#include "play.h"

#include "vector_dot_params.h"

static void vector_dot_magia_cluster(void *arg)
{
    volatile vector_dot_params_t *params;
    const play_fmt_t * restrict src_a;
    const play_fmt_t * restrict src_b;
    volatile float *local_dot;
    play_fmt_t * restrict dst;
    int core_has_leftovers;
    float dot_tmp1;
    float dot_tmp2;
    int len;
    int id;
    int i;

    params = arg;
    src_a = params->src_a;
    src_b = params->src_b;
    dst = params->dst;
    len = params->len;
    local_dot = params->local_dot;

    id = cl_core_id();
    core_has_leftovers = (len % 2) & (id == (len / 2) % NUM_CORES);
    dot_tmp1 = 0;
    dot_tmp2 = 0;

    UNROLL_VEC(2)
    for (i = 2 * id; (i + 1) < len; i += 2 * NUM_CORES) {
        int idx1, idx2;
        float a1, a2;
        float b1, b2;

        idx1 = i;
        idx2 = i + 1;
        a1 = src_a[idx1];
        b1 = src_b[idx1];
        a2 = src_a[idx2];
        b2 = src_b[idx2];

        dot_tmp1 += a1 * b1;
        dot_tmp2 += a2 * b2;
    }

    if (core_has_leftovers)
        dot_tmp1 += src_a[len - 1] * src_b[len - 1];

    local_dot[id] = dot_tmp1 + dot_tmp2;

#if NUM_CORES > 1
    cl_eu_team_barrier();
#endif

    if (id == 0) {
        dot_tmp1 = 0;
        for (i = 0; i < NUM_CORES; i++)
            dot_tmp1 += local_dot[i];
        *dst = dot_tmp1;
    }

#if NUM_CORES > 1
    cl_eu_team_barrier();
#endif
}

int vector_dot_magia_cluster_task(void *params)
{
    cl_eu_team_fork(NUM_CORES, vector_dot_magia_cluster, params);

    return 0;
}
