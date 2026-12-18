#include "tile.h"

#include <math.h>

#include "linalg_lu_decomp_params.h"

static inline int swap_elems(int *vec, const int idx_a, const int idx_b)
{
    int tmp;

    tmp = vec[idx_a];
    vec[idx_a] = vec[idx_b];
    vec[idx_b] = tmp;

    return 0;
}

static inline int swap_rows(float *mat, const int row_a, const int row_b, const int dim_M, const int dim_N)
{
    for (int n = 0; n < dim_N; n++) {
        int idx_a, idx_b;
        float tmp;

        idx_a = row_a * dim_N + n;
        idx_b = row_b * dim_N + n;

        tmp = mat[idx_a];
        mat[idx_a] = mat[idx_b];
        mat[idx_b] = tmp;
    }

    return 0;
}

static inline int set_permutation_identity(int *vec, const int len)
{
    int num_ops;
    int rem_ops;
    int start;
    int block;
    int left;
    int end;
    int id;
    int op;
    int i;

    id = cl_core_id();
    block = len / NUM_CORES;
    left = len % NUM_CORES;
    start = id * block + (id < left ? id : left);
    end = start + block + (id < left ? 1 : 0);
    num_ops = (end - start) / 2;
    rem_ops = (end - start) % 2;
    i = start;
    op = 0;

    do {
        vec[i] = i;
        vec[i + 1] = (i + 1);

        i += 2;
        op++;
    } while (op < num_ops);

    if (rem_ops)
        vec[end - 1] = (end - 1);

#if NUM_CORES > 1
    cl_eu_team_barrier();
#endif

    return 0;
}

static void linalg_lu_decomp_magia_cluster(void *arg)
{
    volatile linalg_lu_decomp_params_t *params;
    float *mat;
    int *perm;
    int dim_M;
    int dim_N;

    const float ONE_f = 1;
    float p_inv;
    int dim_min;
    int id;

    params = arg;
    mat = params->mat;
    perm = params->perm;
    dim_M = params->dim_M;
    dim_N = params->dim_N;

    set_permutation_identity(perm, dim_M);

    id = cl_core_id();
    dim_min = dim_M < dim_N ? dim_M : dim_N;

    for (int k = 0; k < dim_min; k++) {
        if (id == 0) {
            /* Partial Pivoting */
            int row_max;
            float max_val;
            float cur_val;

            row_max = k;
            max_val = fabs(mat[k * dim_N + k]);

            for (int m = k + 1; m < dim_M; m++) {
                cur_val = fabs(mat[m * dim_N + k]);
                if (cur_val > max_val) {
                    row_max = m;
                    max_val = cur_val;
                }
            }

            if (row_max != k) {
                swap_rows(mat, k, row_max, dim_M, dim_N);
                swap_elems(perm, k, row_max);
            }

            params->pivot = mat[k * dim_N + k];
            if (params->pivot == 0) {
#ifdef  ENABLE_LOGGING
                printf("ERROR | Zero pivot found at position %d during LU decomposition - Matrix is singular\n", k);
#endif  /* ENABLE_LOGGING */
                params->ret = -1;
            } else {
                params->p_inv = ONE_f / params->pivot;
            }
        }   /* id 0 */

#if NUM_CORES > 1
        cl_eu_team_barrier();
#endif

        if (params->ret)
            return;
        p_inv = params->p_inv;

        /* Gaussian Elimination */
        int start;
        int block;
        int left;
        int end;

        block = (dim_M - (k + 1)) / NUM_CORES;
        left = (dim_M - (k + 1)) % NUM_CORES;
        start = id * block + (id < left ? id : left) + (k + 1);
        end = start + block + (id < left ? 1 : 0);

        for (int m = start; m < end; m++) {
            float factor;

            factor = mat[m * dim_N + k] * p_inv;
            mat[m * dim_N + k] = factor;

            for (int n = k + 1; n < dim_N; n++)
                mat[m * dim_N + n] -= factor * mat[k * dim_N + n];
        }

#if NUM_CORES > 1
        cl_eu_team_barrier();
#endif

    }
}

int linalg_lu_decomp_magia_cluster_task(void *params)
{
    cl_eu_team_fork(NUM_CORES, linalg_lu_decomp_magia_cluster, params);

    return ((volatile linalg_lu_decomp_params_t *) params)->ret;
}
