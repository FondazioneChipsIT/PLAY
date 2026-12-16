#include "tile.h"

#include "vector_axpy_params.h"

static void vector_axpy_magia_cluster(void *arg)
{
    volatile vector_axpy_params_t *params;
    const float *src_a;
    const float *src_b;
    float alpha;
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
    src_a = params->src_a;
    src_b = params->src_b;
    alpha = params->alpha;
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
        float a1, a2;
        float b1, b2;

        idx1 = i;
        idx2 = i + 1;
        a1 = src_a[idx1];
        b1 = src_b[idx1];
        a2 = src_a[idx2];
        b2 = src_b[idx2];

        dst[idx1] = a1 * alpha + b1;
        dst[idx2] = a2 * alpha + b2;

        i += 2;
        op++;
    } while (op < tot_ops);

    if (rem_ops)
        dst[end - 1] = src_a[end - 1] * alpha + src_b[end - 1];

#if NUM_CORES > 1
    cl_eu_team_barrier();
#endif
}

int vector_axpy_magia_cluster_task(void *params)
{
    cl_eu_team_fork(NUM_CORES, vector_axpy_magia_cluster, params);

    return 0;
}
