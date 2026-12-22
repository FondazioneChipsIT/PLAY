#include "tile.h"

#include "play.h"

#include "linalg_gemv_params.h"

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

static void linalg_gemv_magia_cluster(void *arg)
{
    volatile linalg_gemv_params_t *params;
    const play_fmt_t * restrict vec_x;
    const play_fmt_t * restrict vec_y;
    const play_fmt_t * restrict mat;
    play_fmt_t * restrict dst;
    play_fmt_t alpha;
    play_fmt_t beta;
    int row_start;
    int rows_quad;
    int row_end;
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
            vector_set_all_cluster(dst, 0, dim_M);
        else if (beta == ONE_f)
            vector_memcpy_cluster(vec_y, dst, dim_M);
        else
            vector_scale_cluster(vec_y, beta, dst, dim_M);
        return;
    }

    id = cl_core_id();
    block = dim_M / NUM_CORES;
    left = dim_M % NUM_CORES;
    row_start = id * block + (id < left ? id : left);
    row_end = row_start + block + (id < left ? 1 : 0);
    rows_quad = row_start + ((row_end - row_start) & ~3);

    for (m = row_start; m < rows_quad; m += 4) {
        const play_fmt_t *mat0;
        const play_fmt_t *mat1;
        const play_fmt_t *mat2;
        const play_fmt_t *mat3;
        float sum0, sum1;
        float sum2, sum3;

        mat0 = &mat[m * dim_N];
        mat1 = &mat[(m + 1) * dim_N];
        mat2 = &mat[(m + 2) * dim_N];
        mat3 = &mat[(m + 3) * dim_N];
        sum0 = 0;
        sum1 = 0;
        sum2 = 0;
        sum3 = 0;
        for (n = 0; n < dim_N; n++) {
            float x;

            x = vec_x[n];
            sum0 += mat0[n] * x;
            sum1 += mat1[n] * x;
            sum2 += mat2[n] * x;
            sum3 += mat3[n] * x;
        }

        dst[m] = alpha * sum0 + beta * vec_y[m];
        dst[m + 1] = alpha * sum1 + beta * vec_y[m + 1];
        dst[m + 2] = alpha * sum2 + beta * vec_y[m + 2];
        dst[m + 3] = alpha * sum3 + beta * vec_y[m + 3];
    }

    for (; m < row_end; m++) {      /* leftover rows, one at a time with two accumulators */
        const play_fmt_t *mat0;
        float sum0, sum1;

        mat0 = &mat[m * dim_N];
        sum0 = 0;
        sum1 = 0;
        for (n = 0; (n + 1) < dim_N; n += 2) {
            sum0 += mat0[n] * vec_x[n];
            sum1 += mat0[n + 1] * vec_x[n + 1];
        }
        if (n < dim_N)
            sum0 += mat0[n] * vec_x[n];

        dst[m] = alpha * (sum0 + sum1) + beta * vec_y[m];
    }

#if NUM_CORES > 1
    cl_eu_team_barrier();
#endif
}

int linalg_gemv_magia_cluster_task(void *params)
{
    cl_eu_team_fork(NUM_CORES, linalg_gemv_magia_cluster, params);

    return 0;
}
