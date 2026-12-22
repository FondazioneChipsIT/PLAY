#include "tile.h"

#include "linalg_lu_solve_params.h"

static void linalg_lu_solve_magia_cluster(void *arg)
{
    volatile linalg_lu_solve_params_t *params;
    volatile float *local_sum;
    const play_fmt_t *mat;
    const play_fmt_t *vec;
    const int *perm;
    play_fmt_t *result;
    play_fmt_t *y;
    int dim_M;
    int dim_N;

    const play_fmt_t *mat_m;
    int num_ops;
    int rem_ops;
    float sum;
    int block;
    int start;
    int left;
    int end;
    int id;
    int op;
    int m, k, i;

    params = arg;
    local_sum = params->local_sum;
    mat = params->mat;
    vec = params->vec;
    perm = params->perm;
    result = params->result;
    y = params->y;
    dim_M = params->dim_M;
    dim_N = params->dim_N;

    id = cl_core_id();

    /* Forward substitution (L * y = perm * v) */
    for (m = 0; m < dim_M; m++) {
        float sum1, sum2;

        mat_m = &mat[m * dim_N];
        block = m / NUM_CORES;
        left = m % NUM_CORES;
        start = id * block + (id < left ? id : left);
        end = start + block + (id < left ? 1 : 0);
        num_ops = (end - start) / 2;
        rem_ops = (end - start) % 2;
        sum1 = 0;
        sum2 = 0;
        k = start;
        for (op = 0; op < num_ops; op++) {
            sum1 += mat_m[k] * y[k];
            sum2 += mat_m[k + 1] * y[k + 1];
            k += 2;
        }
        if (rem_ops)
            sum1 += mat_m[end - 1] * y[end - 1];

        local_sum[id] = sum1 + sum2;

#if NUM_CORES > 1
        cl_eu_team_barrier();
#endif

        if (id == 0) {
            sum = 0;
            for (i = 0; i < NUM_CORES; i++)
                sum += local_sum[i];
            y[m] = vec[perm[m]] - sum;
        }

#if NUM_CORES > 1
        cl_eu_team_barrier();
#endif
    }

    /* Backward substitution (U * x = y) */
    for (m = (dim_M - 1); m >= 0; m--) {
        float sum1, sum2;

        mat_m = &mat[m * dim_N];
        block = (dim_N - (m + 1)) / NUM_CORES;
        left = (dim_N - (m + 1)) % NUM_CORES;
        start = id * block + (id < left ? id : left) + (m + 1);
        end = start + block + (id < left ? 1 : 0);
        num_ops = (end - start) / 2;
        rem_ops = (end - start) % 2;
        sum1 = 0;
        sum2 = 0;
        k = start;
        for (op = 0; op < num_ops; op++) {
            sum1 += mat_m[k] * result[k];
            sum2 += mat_m[k + 1] * result[k + 1];
            k += 2;
        }
        if (rem_ops)
            sum1 += mat_m[end - 1] * result[end - 1];

        local_sum[id] = sum1 + sum2;

#if NUM_CORES > 1
        cl_eu_team_barrier();
#endif

        if (id == 0) {
            sum = 0;
            for (i = 0; i < NUM_CORES; i++)
                sum += local_sum[i];
            result[m] = (y[m] - sum) / mat_m[m];
        }

#if NUM_CORES > 1
        cl_eu_team_barrier();
#endif
    }
}

int linalg_lu_solve_magia_cluster_task(void *params)
{
    cl_eu_team_fork(NUM_CORES, linalg_lu_solve_magia_cluster, params);

    return 0;
}
