#include "tile.h"

#include "vector_offset_params.h"

static void vector_offset_magia_cluster(void *arg)
{
    volatile vector_offset_params_t *params;
    const float *src;
    float offset;
    float *dst;
    int len;

    int rem_ops;
    int tot_ops;
    int block;
    int start;
    int left;
    int end;
    int op;
    int id;
    int i;

    params = arg;
    src = params->src;
    offset = params->offset;
    dst = params->dst;
    len = params->len;

    id = cl_core_id();
    block = len / NUM_CORES;
    left = len % NUM_CORES;
    start = id * block + (id < left ? id : left);
    end = start + block + (id < left ? 1 : 0);
    tot_ops = (end - start) / 2;
    rem_ops = tot_ops % 2;
    i = start;
    op = 0;

    do {
        int idx1, idx2;
        float src1, src2;

        idx1 = i;
        idx2 = i + 1;
        src1 = src[idx1];
        src2 = src[idx2];

        dst[idx1] = src1 + offset;
        dst[idx2] = src2 + offset;

        i += 2;
        op++;
    } while (op < tot_ops);

    if (rem_ops)
        dst[end - 1] = src[end - 1] + offset;

#if NUM_CORES > 1
    cl_eu_team_barrier();
#endif
}

int vector_offset_magia_cluster_task(void *params)
{
    cl_eu_team_fork(NUM_CORES, vector_offset_magia_cluster, params);

    return 0;
}
