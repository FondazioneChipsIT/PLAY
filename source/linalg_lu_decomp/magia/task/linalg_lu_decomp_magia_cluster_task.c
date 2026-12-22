#include "tile.h"

#include <math.h>

#include "linalg_lu_decomp_params.h"

static const float ONE_f = 1.0f;

static inline int swap_elems(int * restrict vec, const int idx_a, const int idx_b)
{
    int tmp;

    tmp = vec[idx_a];
    vec[idx_a] = vec[idx_b];
    vec[idx_b] = tmp;

    return 0;
}

static inline int set_permutation_identity(int * restrict vec, const int len)
{
    int core_has_leftovers;
    int id;
    int i;

    id = cl_core_id();
    core_has_leftovers = (len % 2) & (id == (len / 2) % NUM_CORES);

    for (i = 2 * id; (i + 1) < len; i += 2 * NUM_CORES) {
        vec[i] = i;
        vec[i + 1] = i + 1;
    }
    if (core_has_leftovers)
        vec[len - 1] = len - 1;

#if NUM_CORES > 1
    cl_eu_team_barrier();
#endif

    return 0;
}

static void linalg_lu_decomp_magia_cluster(void *arg)
{
    volatile linalg_lu_decomp_params_t *params;
    volatile float *local_max;
    volatile float *local_val;
    volatile int *local_row;
    play_fmt_t *mat;
    int *perm;
    int dim_M;
    int dim_N;

    const play_fmt_t *mat_k;
    float max_val;
    float p_inv;
    float val;
    int row_max;
    int dim_min;
    int n_cand;
    int block;
    int start;
    int left;
    int end;
    int id;
    int m, n, k, i;

    params = arg;
    local_max = params->local_max;
    local_val = params->local_val;
    local_row = params->local_row;
    mat = params->mat;
    perm = params->perm;
    dim_M = params->dim_M;
    dim_N = params->dim_N;

    set_permutation_identity(perm, dim_M);

    id = cl_core_id();
    dim_min = dim_M < dim_N ? dim_M : dim_N;

    /* Partial pivoting is distributed: every core keeps the first largest |value| of the
     * column among its own rows (here for column 0, then as a by-product of the elimination),
     * so each step reduces NUM_CORES candidates instead of scanning the column on core 0 */
    block = dim_M / NUM_CORES;
    left = dim_M % NUM_CORES;
    start = id * block + (id < left ? id : left);
    end = start + block + (id < left ? 1 : 0);
    max_val = -1;
    val = 0;
    row_max = -1;

    for (m = start; m < end; m++) {
        float v, a;

        v = mat[m * dim_N];
        a = fabsf(v);
        if (a > max_val) {
            max_val = a;
            val = v;
            row_max = m;
        }
    }

    local_max[id] = max_val;
    local_val[id] = val;
    local_row[id] = row_max;

    for (k = 0; k < dim_min; k++) {
        mat_k = &mat[k * dim_N];

#if NUM_CORES > 1
        cl_eu_team_barrier();
#endif

        /* same reduction on every core, in core order: the first largest |value| wins */
        max_val = -1;
        for (i = 0; i < NUM_CORES; i++) {
            if (local_max[i] > max_val) {
                max_val = local_max[i];
                val = local_val[i];
                row_max = local_row[i];
            }
        }

        if (val == 0) {
#ifdef  ENABLE_LOGGING
            printf("ERROR | Zero pivot found at position %d during LU decomposition - Matrix is singular\n", k);
#endif  /* ENABLE_LOGGING */
            if (id == 0)
                params->ret = -1;
            return;
        }
        p_inv = ONE_f / val;

        if (row_max != k) {
            /* rows k and row_max are swapped by columns, one slice per core */
            block = dim_N / NUM_CORES;
            left = dim_N % NUM_CORES;
            start = id * block + (id < left ? id : left);
            end = start + block + (id < left ? 1 : 0);

            for (n = start; n < end; n++) {
                float tmp;

                tmp = mat[k * dim_N + n];
                mat[k * dim_N + n] = mat[row_max * dim_N + n];
                mat[row_max * dim_N + n] = tmp;
            }

            if (id == 0)
                swap_elems(perm, k, row_max);
        }

#if NUM_CORES > 1
        cl_eu_team_barrier();
#endif

        /* Gaussian elimination; the updated rows are the pivot candidates of column k + 1 */
        block = (dim_M - (k + 1)) / NUM_CORES;
        left = (dim_M - (k + 1)) % NUM_CORES;
        start = id * block + (id < left ? id : left) + (k + 1);
        end = start + block + (id < left ? 1 : 0);
        /* candidates of column k + 1; the last step has none and reads column k */
        n_cand = (k + 1 < dim_N) ? k + 1 : k;
        max_val = -1;
        val = 0;
        row_max = -1;

        for (m = start; m < end; m++) {
            play_fmt_t *mat_m;
            float factor;
            float v, a;

            mat_m = &mat[m * dim_N];
            factor = mat_m[k] * p_inv;
            mat_m[k] = factor;

            for (n = k + 1; n < dim_N; n++)
                mat_m[n] -= factor * mat_k[n];

            v = mat_m[n_cand];
            a = fabsf(v);
            if (a > max_val) {
                max_val = a;
                val = v;
                row_max = m;
            }
        }

        local_max[id] = max_val;
        local_val[id] = val;
        local_row[id] = row_max;
    }

#if NUM_CORES > 1
    cl_eu_team_barrier();
#endif
}

int linalg_lu_decomp_magia_cluster_task(void *params)
{
    cl_eu_team_fork(NUM_CORES, linalg_lu_decomp_magia_cluster, params);

    return ((volatile linalg_lu_decomp_params_t *) params)->ret;
}
