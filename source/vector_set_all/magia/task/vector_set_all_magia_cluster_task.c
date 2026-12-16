#include "tile.h"

#include "vector_set_all_params.h"

static void vector_set_all_magia_cluster(void *arg)
{
    volatile vector_set_all_params_t *params;
    float *vec;
    float val;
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
    vec = params->vec;
    val = params->val;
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

        idx1 = i;
        idx2 = i + 1;

        vec[idx1] = val;
        vec[idx2] = val;

        i += 2;
        op++;
    } while (op < tot_ops);

    if (rem_ops)
        vec[end - 1] = val;

#if NUM_CORES > 1
    cl_eu_team_barrier();
#endif
}

int vector_set_all_magia_cluster_task(void *params)
{
    cl_eu_team_fork(NUM_CORES, vector_set_all_magia_cluster, params);

    return 0;
}
