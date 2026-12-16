#include "tile.h"

#include "vector_dot_params.h"

static void vector_dot_magia_cluster(void *arg)
{
    volatile vector_dot_params_t *params;
    const float *src_a;
    const float *src_b;
    float *dst;
    int len;

    float dot_tmp1;
    float dot_tmp2;
    float dot;
    int rem_ops;
    int tot_ops;
    int block;
    int start;
    int left;
    int end;
    int id;
    int op;
    int i;

    params = arg;
    src_a = params->src_a;
    src_b = params->src_b;
    dst = params->dst;
    len = params->len;

    id = cl_core_id();
    block = len / NUM_CORES;
    left = len % NUM_CORES;
    start = id * block + (id < left ? id : left);
    end = start + block + (id < left ? 1 : 0);
    tot_ops = (end - start) / 2;
    rem_ops = tot_ops % 2;
    dot_tmp1 = 0;
    dot_tmp2 = 0;
    i = start;
    op = 0;

    do {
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
        i += 2;
        op++;
    } while (op < tot_ops);

    if (rem_ops)
        dot_tmp1 += src_a[end - 1] * src_b[end - 1];

    /* Only master core computes final dot prod */
    params->partial[id] = dot_tmp1 + dot_tmp2;

#if NUM_CORES > 1
    cl_eu_team_barrier();
#endif

    if (id == 0) {
        dot = 0;
        for (i = 0; i < NUM_CORES; i++)
            dot += params->partial[i];
        *dst = dot;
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
