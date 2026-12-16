#include "tile.h"

#include "vector_min_params.h"

static void vector_min_magia_cluster(void *arg)
{
    volatile vector_min_params_t *params;
    const float *src;
    float *min;
    int len;

    float min_tmp;
    int block;
    int start;
    int left;
    int end;
    int id;
    int i;

    params = arg;
    src = params->src;
    min = params->min;
    len = params->len;

    id = cl_core_id();
    block = len / NUM_CORES;
    left = len % NUM_CORES;
    start = id * block + (id < left ? id : left);
    end = start + block + (id < left ? 1 : 0);
    min_tmp = src[start];

    for (i = (start + 1); (i + 3) < end; i += 4) {
        int idx1, idx2, idx3, idx4;
        float src1, src2, src3, src4;

        idx1 = i;
        idx2 = i + 1;
        idx3 = i + 2;
        idx4 = i + 3;

        src1 = src[idx1];
        src2 = src[idx2];
        src3 = src[idx3];
        src4 = src[idx4];

        min_tmp = src1 < min_tmp ? src1 : min_tmp;
        min_tmp = src2 < min_tmp ? src2 : min_tmp;
        min_tmp = src3 < min_tmp ? src3 : min_tmp;
        min_tmp = src4 < min_tmp ? src4 : min_tmp;
    }

    for (; i < end; i++) {
        if (src[i] < min_tmp)
            min_tmp = src[i];
    }

    params->local_min[id] = min_tmp;

#if NUM_CORES > 1
    cl_eu_team_barrier();
#endif

    /* Only master core finds absolute minimum */
    if (id == 0) {
        min_tmp = params->local_min[0];
        for (i = 1; i < NUM_CORES; i++) {
            if (params->local_min[i] < min_tmp)
                min_tmp = params->local_min[i];
        }
        *min = min_tmp;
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
