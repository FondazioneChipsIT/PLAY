#include "tile.h"

#include "linalg_lu_solve_params.h"

static inline void barrier()
{
#if NUM_CORES > 1
    cl_eu_team_barrier();
#endif
}

static void linalg_lu_solve_magia_cluster(void *arg)
{
    volatile linalg_lu_solve_params_t *params;
    const float *mat;
    const float *vec;
    const int *perm;
    float *result;
    float *y;
    int dim_M;
    int dim_N;

    float local_sum;
    int perm_idx;
    int tot_ops;
    int rem_ops;
    float sum;
    int start;
    int block;
    int left;
    int end;
    int id;
    int op;
    int k;

    params = arg;
    mat = params->mat;
    vec = params->vec;
    perm = params->perm;
    result = params->result;
    y = params->y;
    dim_M = params->dim_M;
    dim_N = params->dim_N;

    id = cl_core_id();

    /* Forward substitution (L * y = perm * v) */
    for (int m = 0; m < dim_M; m++) {
        sum = 0;
        local_sum = 0;
        perm_idx = perm[m];

        block = m / NUM_CORES;
        left = m % NUM_CORES;
        start = id * block + (id < left ? id : left);
        end = start + block + (id < left ? 1 : 0);
        tot_ops = (end - start) / 2;
        rem_ops = (end - start) % 2;
        k = start;
        op = 0;

        if (tot_ops != 0) {
            do {
                float y1, y2;
                float mat1, mat2;

                y1 = y[k];
                y2 = y[k + 1];
                mat1 = mat[m * dim_N + k];
                mat2 = mat[m * dim_N + (k + 1)];

                local_sum += mat1 * y1;
                local_sum += mat2 * y2;

                k += 2;
                op++;
            } while (op < tot_ops);
        }

        if (rem_ops)
            local_sum += mat[m * dim_N + (end - 1)] * y[end - 1];

        params->sum[id] = local_sum;

        barrier();
        if (id == 0) {
            for (int i = 0; i < NUM_CORES; i++)
                sum += params->sum[i];
            y[m] = vec[perm_idx] - sum;
        }
        barrier();
    }

    /* Backward substitution (U * x = y) */
    for (int m = (dim_M - 1); m >= 0; m--) {
        sum = 0;
        local_sum = 0;

        block = (dim_N - (m + 1)) / NUM_CORES;
        left = (dim_N - (m + 1)) % NUM_CORES;
        start = id * block + (id < left ? id : left) + (m + 1);
        end = start + block + (id < left ? 1 : 0);
        tot_ops = (end - start) / 2;
        rem_ops = (end - start) % 2;
        k = start;
        op = 0;

        if (tot_ops != 0) {
            do {
                float mat1, mat2;
                float result1, result2;

                result1 = result[k];
                result2 = result[k + 1];
                mat1 = mat[m * dim_N + k];
                mat2 = mat[m * dim_N + (k + 1)];

                local_sum += mat1 * result1;
                local_sum += mat2 * result2;

                k += 2;
                op++;
            } while (op < tot_ops);
        }

        if (rem_ops)
            local_sum += mat[m * dim_N + (end - 1)] * result[end - 1];

        params->sum[id] = local_sum;

        barrier();
        if (id == 0) {
            for (int i = 0; i < NUM_CORES; i++)
                sum += params->sum[i];
            result[m] = (y[m] - sum) / mat[m * dim_N + m];
        }
        barrier();
    }
}

int linalg_lu_solve_magia_cluster_task(void *params)
{
    cl_eu_team_fork(NUM_CORES, linalg_lu_solve_magia_cluster, params);

    return 0;
}
