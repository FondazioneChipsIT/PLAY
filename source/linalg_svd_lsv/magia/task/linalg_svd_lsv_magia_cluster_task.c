#include "tile.h"

#include "linalg_svd_lsv_params.h"

static const float ONE_f = 1.0f;
static const float EPSILON = 1e-12f;

/* one column k of dst: dst[m][k] = (src[m][:] . mat_V[:][k]) * s_inv, or 0 when s is below EPSILON */
static inline void lsv_column(const play_fmt_t * restrict src, const play_fmt_t * restrict mat_V, const play_fmt_t * restrict vec_S, play_fmt_t * restrict dst, const int dim_M, const int dim_N, const int k)
{
    float sum1, sum2;
    float s_inv;
    float s;
    int m, n;

    s = vec_S[k];
    if (s < EPSILON) {
        for (m = 0; m < dim_M; m++)
            dst[m * dim_N + k] = 0;
        return;
    }
    s_inv = ONE_f / s;

    for (m = 0; m < dim_M; m++) {
        const play_fmt_t *src_m;

        src_m = &src[m * dim_N];
        sum1 = 0;
        sum2 = 0;
        for (n = 0; (n + 1) < dim_N; n += 2) {
            sum1 += src_m[n] * mat_V[n * dim_N + k];
            sum2 += src_m[n + 1] * mat_V[(n + 1) * dim_N + k];
        }
        if (n < dim_N)
            sum1 += src_m[n] * mat_V[n * dim_N + k];

        dst[m * dim_N + k] = (sum1 + sum2) * s_inv;
    }
}

static void linalg_svd_lsv_magia_cluster(void *arg)
{
    volatile linalg_svd_lsv_params_t *params;
    const play_fmt_t *src;
    play_fmt_t *mat_V;
    play_fmt_t *vec_S;
    play_fmt_t *dst;
    int dim_M;
    int dim_N;
    float s0_inv, s1_inv;
    int cols_pair;
    int col_start;
    float s0, s1;
    int col_end;
    int block;
    int left;
    int id;
    int k, m, n;

    params = arg;
    src = params->src;
    mat_V = params->mat_V;
    vec_S = params->vec_S;
    dst = params->dst;
    dim_M = params->dim_M;
    dim_N = params->dim_N;

    id = cl_core_id();
    block = dim_N / NUM_CORES;
    left = dim_N % NUM_CORES;
    col_start = id * block + (id < left ? id : left);
    col_end = col_start + block + (id < left ? 1 : 0);
    cols_pair = col_start + ((col_end - col_start) & ~1);

    /* 2x2 blocks of dst (rows m, m+1 x columns k, k+1): every step over n loads two
     * elements of src and two of mat_V and feeds four independent FMAs */
    for (k = col_start; k < cols_pair; k += 2) {    /* columns k, k+1 of dst */
        const play_fmt_t *mat_V_k;

        s0 = vec_S[k];
        s1 = vec_S[k + 1];
        if (s0 < EPSILON || s1 < EPSILON) {
            lsv_column(src, mat_V, vec_S, dst, dim_M, dim_N, k);
            lsv_column(src, mat_V, vec_S, dst, dim_M, dim_N, k + 1);
            continue;
        }
        s0_inv = ONE_f / s0;
        s1_inv = ONE_f / s1;
        mat_V_k = &mat_V[k];    /* mat_V[n][k], mat_V[n][k + 1] */

        for (m = 0; (m + 1) < dim_M; m += 2) {      /* rows m, m+1 of dst */
            const play_fmt_t *src_m0;
            const play_fmt_t *src_m1;
            float sum00, sum01;
            float sum10, sum11;

            src_m0 = &src[m * dim_N];
            src_m1 = src_m0 + dim_N;
            sum00 = 0;
            sum01 = 0;
            sum10 = 0;
            sum11 = 0;

            for (n = 0; n < dim_N; n++) {
                float src0, src1;
                float v0, v1;

                src0 = src_m0[n];
                src1 = src_m1[n];
                v0 = mat_V_k[n * dim_N];
                v1 = mat_V_k[n * dim_N + 1];

                sum00 += src0 * v0;
                sum01 += src0 * v1;
                sum10 += src1 * v0;
                sum11 += src1 * v1;
            }

            dst[m * dim_N + k] = sum00 * s0_inv;
            dst[m * dim_N + (k + 1)] = sum01 * s1_inv;
            dst[(m + 1) * dim_N + k] = sum10 * s0_inv;
            dst[(m + 1) * dim_N + (k + 1)] = sum11 * s1_inv;
        }

        if (m < dim_M) {    /* odd dim_M: last row, 1x2 block */
            const play_fmt_t *src_m0;
            float sum0, sum1;

            src_m0 = &src[m * dim_N];
            sum0 = 0;
            sum1 = 0;

            for (n = 0; n < dim_N; n++) {
                float src0;

                src0 = src_m0[n];
                sum0 += src0 * mat_V_k[n * dim_N];
                sum1 += src0 * mat_V_k[n * dim_N + 1];
            }

            dst[m * dim_N + k] = sum0 * s0_inv;
            dst[m * dim_N + (k + 1)] = sum1 * s1_inv;
        }
    }

    if (k < col_end)        /* odd number of columns for this core */
        lsv_column(src, mat_V, vec_S, dst, dim_M, dim_N, k);

#if NUM_CORES > 1
    cl_eu_team_barrier();
#endif
}

int linalg_svd_lsv_magia_cluster_task(void *params)
{
    cl_eu_team_fork(NUM_CORES, linalg_svd_lsv_magia_cluster, params);

    return 0;
}
