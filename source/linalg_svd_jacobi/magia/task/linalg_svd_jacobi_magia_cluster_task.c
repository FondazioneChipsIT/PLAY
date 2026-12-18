#include "tile.h"

#include <stdbool.h>
#include <math.h>

#include "linalg_svd_jacobi_params.h"

static inline void barrier()
{
#if NUM_CORES > 1
    cl_eu_team_barrier();
#endif
}

static int matrix_set_identity(float *mat, const int dim_M)
{
    const float ONE_f = 1.0f;
    int start;
    int block;
    int left;
    int end;
    int id;

    id = cl_core_id();
    block = dim_M / NUM_CORES;
    left = dim_M % NUM_CORES;
    start = id * block + (id < left ? id : left);
    end = start + block + (id < left ? 1 : 0);

    for (int m = start; m < end; m++)
            mat[m * dim_M + m] = ONE_f;

    barrier();

    return 0;
}

static void linalg_svd_jacobi_magia_cluster(void *arg)
{
    volatile linalg_svd_jacobi_params_t *params;
    float *mat;
    float *mat_V;
    float *vec_S;
    int dim_M;

    const float ZERO_f = 0.0f;
    const float ONE_f = 1.0f;
    const float TWO_f = 2.0f;
    const int MAX_ITER = 200;
    const float EPSILON = 1e-12;

    int pairs_per_round;
    float local_max;
    int pair_start;
    int pair_end;
    int even_dim;
    int block;
    int left;
    int iter;
    int id;

    params = arg;
    mat = params->mat;
    mat_V = params->mat_V;
    vec_S = params->vec_S;
    dim_M = params->dim_M;

    matrix_set_identity(mat_V, dim_M);

    id = cl_core_id();
    even_dim = (dim_M % 2 == 0) ? dim_M : (dim_M + 1);
    pairs_per_round = even_dim / 2;

    block = pairs_per_round / NUM_CORES;
    left = pairs_per_round % NUM_CORES;
    pair_start = id * block + (id < left ? id : left);
    pair_end = pair_start + block + (id < left ? 1 : 0);

    if (pairs_per_round < NUM_CORES) {
#ifdef ENABLE_LOGGING
        if (id == 0)
            printf("ERROR | Problem dimension is too small for the number of cores. Increase problem dimension or use less cores\n");
#endif
        params->ret = -1;
        return;
    }

    iter = 0;
    while (iter++ < MAX_ITER) {

        for (int round = 0; round < (even_dim - 1); round++) {
            local_max = 0;

            for (int pair = pair_start; pair < pair_end; pair++) {
                bool compute;
                float cos;
                float sin;
                float tau;
                float t;
                int i;
                int j;

                barrier();

                i = (round + pair) % (even_dim - 1);
                j = (pair == 0) ? (even_dim - 1) : ((even_dim - 1 - pair + round) % (even_dim - 1));

                compute = true;
                if (i >= dim_M || j >= dim_M)
                    compute = false;

                if (fabs(mat[i * dim_M + j]) < EPSILON)
                    compute = false;

                if (compute) {
                    tau = (mat[j * dim_M + j] - mat[i * dim_M + i]) / (TWO_f * mat[i * dim_M + j]);
                    if (tau >= ZERO_f)
                        t = ONE_f / (tau + sqrtf(ONE_f + tau * tau));
                    else
                        t = ONE_f / (tau - sqrtf(ONE_f + tau * tau));

                    cos = ONE_f / sqrtf(ONE_f + t * t);
                    sin = t * cos;

                    /* Update rows i and j of MAT */
                    for (int m = 0; m < dim_M; m++) {
                        float im;
                        float jm;

                        im = mat[i * dim_M + m];
                        jm = mat[j * dim_M + m];

                        mat[i * dim_M + m] = (cos * im) - (sin * jm);
                        mat[j * dim_M + m] = (sin * im) + (cos * jm);
                    }
                }

                barrier();

                if (compute) {
                    /* Update cols i and j of MAT */
                    for (int n = 0; n < dim_M; n++) {
                        float ni;
                        float nj;

                        ni = mat[n * dim_M + i];
                        nj = mat[n * dim_M + j];

                        mat[n * dim_M + i] = (cos * ni) - (sin * nj);
                        mat[n * dim_M + j] = (sin * ni) + (cos * nj);
                    }

                    /* Update cols i and j of V */
                    for (int n = 0; n < dim_M; n++) {
                        float ni;
                        float nj;

                        ni = mat_V[n * dim_M + i];
                        nj = mat_V[n * dim_M + j];

                        mat_V[n * dim_M + i] = (cos * ni) - (sin * nj);
                        mat_V[n * dim_M + j] = (sin * ni) + (cos * nj);
                    }

                    if (fabs(mat[i * dim_M + j]) > local_max)
                        local_max = fabs(mat[i * dim_M + j]);
                }

            } /* End of pairs for this round */

            params->local_max[id] = local_max;

            barrier();

            /* Reduction */
            if (id == 0) {
                float max_offdiag;

                max_offdiag = params->local_max[0];
                for (int cid = 1; cid < NUM_CORES; cid++)
                    if (params->local_max[cid] > max_offdiag)
                        max_offdiag = params->local_max[cid];
                params->max_offdiag = max_offdiag;
            }

            barrier();

            if (params->max_offdiag < EPSILON)
                break;

        }   /* Round */

        if (params->max_offdiag < EPSILON)
            break;

    }   /* Iters */

    if (iter >= MAX_ITER) {
#ifdef ENABLE_LOGGING
        if (id == 0)
            printf("ERROR | Problem solution not reached in %d iterations\n", MAX_ITER);
#endif
        params->ret = -1;
        return;
    }

    int start;
    int end;

    block = dim_M / NUM_CORES;
    left = dim_M % NUM_CORES;
    start = id * block + (id < left ? id : left);
    end = start + block + (id < left ? 1 : 0);

    for (int i = start; i < end; i++) {
        if (mat[i * dim_M + i] > 0)
            vec_S[i] = sqrtf(mat[i * dim_M + i]);
        else
            vec_S[i] = 0;
    }

    barrier();
}

int linalg_svd_jacobi_magia_cluster_task(void *params)
{
    cl_eu_team_fork(NUM_CORES, linalg_svd_jacobi_magia_cluster, params);

    return ((volatile linalg_svd_jacobi_params_t *) params)->ret;
}
