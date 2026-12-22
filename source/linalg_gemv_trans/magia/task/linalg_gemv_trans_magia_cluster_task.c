#include "tile.h"

#include "play.h"

#include "linalg_gemv_trans_params.h"

static const float ONE_f = 1.0f;

static inline void vector_set_all_cluster(play_fmt_t * restrict vec, const play_fmt_t val, const int len)
{
    int core_has_leftovers;
    int id;
    int i;

    id = cl_core_id();
    core_has_leftovers = (len % 2) & (id == (len / 2) % NUM_CORES);

    UNROLL(2)
    for (i = 2 * id; (i + 1) < len; i += 2 * NUM_CORES) {
        int idx1, idx2;

        idx1 = i;
        idx2 = i + 1;
        vec[idx1] = val;
        vec[idx2] = val;
    }

    if (core_has_leftovers)
        vec[len - 1] = val;

#if NUM_CORES > 1
    cl_eu_team_barrier();
#endif
}

static inline void vector_memcpy_cluster(const play_fmt_t * restrict src, play_fmt_t * restrict dst, const int len)
{
    int core_has_leftovers;
    int id;
    int i;

    id = cl_core_id();
    core_has_leftovers = (len % 2) & (id == (len / 2) % NUM_CORES);

    UNROLL_VEC(2)
    for (i = 2 * id; (i + 1) < len; i += 2 * NUM_CORES) {
        int idx1, idx2;
        play_fmt_t src1, src2;

        idx1 = i;
        idx2 = i + 1;
        src1 = src[idx1];
        src2 = src[idx2];

        dst[idx1] = src1;
        dst[idx2] = src2;
    }

    if (core_has_leftovers)
        dst[len - 1] = src[len - 1];

#if NUM_CORES > 1
    cl_eu_team_barrier();
#endif
}

static inline void vector_scale_cluster(const play_fmt_t * restrict src, const play_fmt_t val, play_fmt_t * restrict dst, const int len)
{
    int core_has_leftovers;
    int id;
    int i;

    id = cl_core_id();
    core_has_leftovers = (len % 2) & (id == (len / 2) % NUM_CORES);

    UNROLL_VEC(2)
    for (i = 2 * id; (i + 1) < len; i += 2 * NUM_CORES) {
        int idx1, idx2;
        play_fmt_t src1, src2;

        idx1 = i;
        idx2 = i + 1;
        src1 = src[idx1];
        src2 = src[idx2];

        dst[idx1] = src1 * val;
        dst[idx2] = src2 * val;
    }

    if (core_has_leftovers)
        dst[len - 1] = src[len - 1] * val;

#if NUM_CORES > 1
    cl_eu_team_barrier();
#endif
}

static void linalg_gemv_trans_magia_cluster(void *arg)
{
    volatile linalg_gemv_trans_params_t *params;
    const play_fmt_t * restrict vec_x;
    const play_fmt_t * restrict vec_y;
    const play_fmt_t * restrict mat;
    play_fmt_t * restrict dst;
    play_fmt_t alpha;
    play_fmt_t beta;
    int cols_quad;
    int col_start;
    int col_end;
    int dim_M;
    int dim_N;
    int block;
    int left;
    int id;
    int m, n;

    params = arg;
    mat = params->mat;
    vec_x = params->vec_x;
    vec_y = params->vec_y;
    alpha = params->alpha;
    beta = params->beta;
    dst = params->dst;
    dim_M = params->dim_M;
    dim_N = params->dim_N;

    if (alpha == 0) {
        if (beta == 0)
            vector_set_all_cluster(dst, 0, dim_N);
        else if (beta == ONE_f)
            vector_memcpy_cluster(vec_y, dst, dim_N);
        else
            vector_scale_cluster(vec_y, beta, dst, dim_N);
        return;
    }

    id = cl_core_id();
    block = dim_N / NUM_CORES;
    left = dim_N % NUM_CORES;
    col_start = id * block + (id < left ? id : left);
    col_end = col_start + block + (id < left ? 1 : 0);
    cols_quad = col_start + ((col_end - col_start) & ~3);

    for (n = col_start; n < cols_quad; n += 4) {
        const play_fmt_t *mat0;
        float sum0, sum1;
        float sum2, sum3;

        mat0 = &mat[n];
        sum0 = 0;
        sum1 = 0;
        sum2 = 0;
        sum3 = 0;
        for (m = 0; m < dim_M; m++) {
            float x;

            x = vec_x[m];
            sum0 += mat0[m * dim_N] * x;
            sum1 += mat0[m * dim_N + 1] * x;
            sum2 += mat0[m * dim_N + 2] * x;
            sum3 += mat0[m * dim_N + 3] * x;
        }

        dst[n] = alpha * sum0 + beta * vec_y[n];
        dst[n + 1] = alpha * sum1 + beta * vec_y[n + 1];
        dst[n + 2] = alpha * sum2 + beta * vec_y[n + 2];
        dst[n + 3] = alpha * sum3 + beta * vec_y[n + 3];
    }

    for (; n < col_end; n++) {      /* leftover columns, one at a time with two accumulators */
        const play_fmt_t *mat0;
        float sum0, sum1;

        mat0 = &mat[n];
        sum0 = 0;
        sum1 = 0;
        for (m = 0; (m + 1) < dim_M; m += 2) {
            sum0 += mat0[m * dim_N] * vec_x[m];
            sum1 += mat0[(m + 1) * dim_N] * vec_x[m + 1];
        }
        if (m < dim_M)
            sum0 += mat0[m * dim_N] * vec_x[m];

        dst[n] = alpha * (sum0 + sum1) + beta * vec_y[n];
    }

#if NUM_CORES > 1
    cl_eu_team_barrier();
#endif
}

int linalg_gemv_trans_magia_cluster_task(void *params)
{
    cl_eu_team_fork(NUM_CORES, linalg_gemv_trans_magia_cluster, params);

    return 0;
}
