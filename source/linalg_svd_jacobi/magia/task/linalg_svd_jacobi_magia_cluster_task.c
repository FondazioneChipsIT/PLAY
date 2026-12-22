#include "tile.h"

#include <stdbool.h>
#include <math.h>

#include "linalg_svd_jacobi_params.h"

#define MAX_ITER    200

static const float ONE_f = 1.0f;
static const float TWO_f = 2.0f;
static const float EPSILON = 1e-12f;

static int matrix_set_identity(play_fmt_t * restrict mat, const int dim_M)
{
    int id;
    int m;

    id = cl_core_id();
    for (m = id; m < dim_M; m += NUM_CORES)
        mat[m * dim_M + m] = 1;

#if NUM_CORES > 1
    cl_eu_team_barrier();
#endif

    return 0;
}

static void linalg_svd_jacobi_magia_cluster(void *arg)
{
    volatile linalg_svd_jacobi_params_t *params;
    volatile float (*local_max)[NUM_CORES];
    play_fmt_t *mat;
    play_fmt_t *mat_V;
    play_fmt_t *vec_S;
    float *rot;
    int dim_M;

    int pairs_per_round;
    float max_offdiag;
    int pair_start;
    int pair_end;
    int even_dim;
    int block;
    int left;
    int iter;
    int id;
    int round, pair, cid, m, n;

    params = arg;
    local_max = params->local_max;
    mat = params->mat;
    mat_V = params->mat_V;
    vec_S = params->vec_S;
    rot = params->rot;
    dim_M = params->dim_M;

    matrix_set_identity(mat_V, dim_M);

    id = cl_core_id();
    even_dim = (dim_M % 2 == 0) ? dim_M : (dim_M + 1);
    pairs_per_round = even_dim / 2;
    block = pairs_per_round / NUM_CORES;
    left = pairs_per_round % NUM_CORES;
    pair_start = id * block + (id < left ? id : left);
    pair_end = pair_start + block + (id < left ? 1 : 0);
    max_offdiag = 0;

    iter = 0;
    while (iter++ < MAX_ITER) {

        for (round = 0; round < (even_dim - 1); round++) {
            float lmax;

            /* The pairs of a round are disjoint, and no rotation touches the elements
             * (i,i), (j,j), (i,j) of another pair: all the row rotations of the round can
             * go first and all the column rotations after, with one barrier in between
             * instead of two per pair */
            for (pair = pair_start; pair < pair_end; pair++) {
                bool compute;
                float cos;
                float sin;
                float tau;
                float t;
                int i;
                int j;

                /* round + pair and even_dim - 1 - pair + round stay below 2 * (even_dim - 1):
                 * one conditional subtraction instead of the modulo (a division, up to 35
                 * cycles on CV32E40P) */
                i = round + pair;
                if (i >= even_dim - 1)
                    i -= even_dim - 1;
                if (pair == 0) {
                    j = even_dim - 1;
                } else {
                    j = even_dim - 1 - pair + round;
                    if (j >= even_dim - 1)
                        j -= even_dim - 1;
                }

                compute = true;
                if (i >= dim_M || j >= dim_M)
                    compute = false;

                if (compute && fabsf(mat[i * dim_M + j]) < EPSILON)
                    compute = false;

                if (compute) {
                    tau = (mat[j * dim_M + j] - mat[i * dim_M + i]) / (TWO_f * mat[i * dim_M + j]);
                    if (tau >= 0)
                        t = ONE_f / (tau + sqrtf(ONE_f + tau * tau));
                    else
                        t = ONE_f / (tau - sqrtf(ONE_f + tau * tau));

                    cos = ONE_f / sqrtf(ONE_f + t * t);
                    sin = t * cos;

                    /* Update rows i and j of MAT */
                    for (m = 0; m < dim_M; m++) {
                        float im;
                        float jm;

                        im = mat[i * dim_M + m];
                        jm = mat[j * dim_M + m];

                        mat[i * dim_M + m] = (cos * im) - (sin * jm);
                        mat[j * dim_M + m] = (sin * im) + (cos * jm);
                    }
                } else {
                    cos = 0;
                    sin = 0;
                }

                rot[4 * pair] = cos;
                rot[4 * pair + 1] = sin;
                ((int *) rot)[4 * pair + 2] = i;
                ((int *) rot)[4 * pair + 3] = j;
            }

#if NUM_CORES > 1
            cl_eu_team_barrier();
#endif

            lmax = 0;
            for (pair = pair_start; pair < pair_end; pair++) {
                float cos;
                float sin;
                int i;
                int j;

                cos = rot[4 * pair];
                if (cos == 0)
                    continue;

                sin = rot[4 * pair + 1];
                i = ((int *) rot)[4 * pair + 2];
                j = ((int *) rot)[4 * pair + 3];

                /* Update cols i and j of MAT */
                for (n = 0; n < dim_M; n++) {
                    float ni;
                    float nj;

                    ni = mat[n * dim_M + i];
                    nj = mat[n * dim_M + j];

                    mat[n * dim_M + i] = (cos * ni) - (sin * nj);
                    mat[n * dim_M + j] = (sin * ni) + (cos * nj);
                }

                /* Update cols i and j of V */
                for (n = 0; n < dim_M; n++) {
                    float ni;
                    float nj;

                    ni = mat_V[n * dim_M + i];
                    nj = mat_V[n * dim_M + j];

                    mat_V[n * dim_M + i] = (cos * ni) - (sin * nj);
                    mat_V[n * dim_M + j] = (sin * ni) + (cos * nj);
                }

                if (fabsf(mat[i * dim_M + j]) > lmax)
                    lmax = fabsf(mat[i * dim_M + j]);
            }

            local_max[round & 1][id] = lmax;

#if NUM_CORES > 1
            cl_eu_team_barrier();
#endif

            /* every core reduces on its own: no serial step on core 0, no extra barrier */
            max_offdiag = local_max[round & 1][0];
            for (cid = 1; cid < NUM_CORES; cid++)
                if (local_max[round & 1][cid] > max_offdiag)
                    max_offdiag = local_max[round & 1][cid];

            if (max_offdiag < EPSILON)
                break;
        }   /* Round */

        if (max_offdiag < EPSILON)
            break;

    }   /* Iters */

    if (iter >= MAX_ITER) {
#ifdef ENABLE_LOGGING
        if (id == 0)
            printf("ERROR | Problem solution not reached in %d iterations\n", MAX_ITER);
#endif
        if (id == 0)
            params->ret = -1;
        return;
    }

    /* singular values: square roots of the diagonal */
    for (m = id; m < dim_M; m += NUM_CORES) {
        if (mat[m * dim_M + m] > 0)
            vec_S[m] = sqrtf(mat[m * dim_M + m]);
        else
            vec_S[m] = 0;
    }

#if NUM_CORES > 1
    cl_eu_team_barrier();
#endif
}

int linalg_svd_jacobi_magia_cluster_task(void *params)
{
    cl_eu_team_fork(NUM_CORES, linalg_svd_jacobi_magia_cluster, params);

    return ((volatile linalg_svd_jacobi_params_t *) params)->ret;
}
