#include "internal/arch_interface.h"
#include "play.h"

#include "pmsis.h"

#ifdef  CLUSTER

static PI_L1 float ONE_f = 1.0f;

#ifdef PLAY_PACKED

static inline void gemv_trans_col(const play_fmt_t * restrict mat, const play_fmt_t * restrict vec_x, const play_fmt_t * restrict vec_y, const play_fmt_t alpha, const play_fmt_t beta, play_fmt_t * restrict dst, const int n, const int dim_M, const int dim_N)
{
    play_fmt_t sum1;
    play_fmt_t sum2;
    int m;

    sum1 = 0;
    sum2 = 0;
    for (m = 0; (m + 1) < dim_M; m += 2) {
        sum1 += mat[m * dim_N + n] * vec_x[m];
        sum2 += mat[(m + 1) * dim_N + n] * vec_x[m + 1];
    }
    if (m < dim_M)
        sum1 += mat[m * dim_N + n] * vec_x[m];

    dst[n] = alpha * (sum1 + sum2) + beta * vec_y[n];
}

static int linalg_gemv_trans_pulp_open_cluster(const play_fmt_t * restrict mat, const play_fmt_t * restrict vec_x, const play_fmt_t * restrict vec_y, const play_fmt_t alpha, const play_fmt_t beta, play_fmt_t * restrict dst, const int dim_M, const int dim_N)
{
    play_fmt_packed_t alpha_packed;
    play_fmt_packed_t beta_packed;
    play_fmt_packed_t sum_packed1;
    play_fmt_packed_t sum_packed2;
    play_fmt_packed_t x_packed1;
    play_fmt_packed_t x_packed2;
    int core_has_leftovers;
    int pair_start;
    int col_pairs;
    int pair_end;
    int block;
    int left;
    int id;
    int m, n, j;

    if (alpha == 0) {
        if (beta == 0)
            vector_set_all(dst, 0, dim_N);
        else if (beta == ONE_f)
            vector_memcpy(vec_y, dst, dim_N);
        else
            vector_scale(vec_y, beta, dst, dim_N);
        return 0;
    }

    id = pi_core_id();
    col_pairs = dim_N / 2;
    block = col_pairs / NUM_CORES;
    left = col_pairs % NUM_CORES;
    pair_start = id * block + (id < left ? id : left);
    pair_end = pair_start + block + (id < left ? 1 : 0);
    core_has_leftovers = (dim_N % 2) & (id == col_pairs % NUM_CORES);
    alpha_packed[0] = alpha;
    alpha_packed[1] = alpha;
    beta_packed[0] = beta;
    beta_packed[1] = beta;

    for (j = pair_start; j < pair_end; j++) {
        const play_fmt_t *mat0;

        n = 2 * j;
        mat0 = &mat[n];     /* mat[m][n], mat[m][n + 1] */
        sum_packed1[0] = 0;
        sum_packed1[1] = 0;
        sum_packed2[0] = 0;
        sum_packed2[1] = 0;
        for (m = 0; (m + 1) < dim_M; m += 2) {
            x_packed1[0] = vec_x[m];
            x_packed1[1] = x_packed1[0];
            x_packed2[0] = vec_x[m + 1];
            x_packed2[1] = x_packed2[0];

            sum_packed1 += x_packed1 * *(const play_fmt_packed_t *) &mat0[0];
            sum_packed2 += x_packed2 * *(const play_fmt_packed_t *) &mat0[dim_N];
            mat0 += 2 * dim_N;
        }
        if (m < dim_M) {
            x_packed1[0] = vec_x[m];
            x_packed1[1] = x_packed1[0];
            sum_packed1 += x_packed1 * *(const play_fmt_packed_t *) &mat0[0];
        }

        *(play_fmt_packed_t *) &dst[n] = alpha_packed * (sum_packed1 + sum_packed2) + beta_packed * *(const play_fmt_packed_t *) &vec_y[n];
    }

    if (core_has_leftovers)
        gemv_trans_col(mat, vec_x, vec_y, alpha, beta, dst, dim_N - 1, dim_M, dim_N);

#if NUM_CORES > 1
    pi_cl_team_barrier();
#endif

    return 0;
}

#else   /* PLAY_PACKED */

static int linalg_gemv_trans_pulp_open_cluster(const play_fmt_t * restrict mat, const play_fmt_t * restrict vec_x, const play_fmt_t * restrict vec_y, const play_fmt_t alpha, const play_fmt_t beta, play_fmt_t * restrict dst, const int dim_M, const int dim_N)
{
    int cols_quad;
    int col_start;
    int col_end;
    int block;
    int left;
    int id;
    int m, n;

    if (alpha == 0) {
        if (beta == 0)
            vector_set_all(dst, 0, dim_N);
        else if (beta == ONE_f)
            vector_memcpy(vec_y, dst, dim_N);
        else
            vector_scale(vec_y, beta, dst, dim_N);
        return 0;
    }

    id = pi_core_id();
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
    pi_cl_team_barrier();
#endif

    return 0;
}

#endif  /* PLAY_PACKED */

#else   /* CLUSTER */

static float ONE_f = 1.0f;

static int linalg_gemv_trans_pulp_open_fc(const play_fmt_t * restrict mat, const play_fmt_t * restrict vec_x, const play_fmt_t * restrict vec_y, const play_fmt_t alpha, const play_fmt_t beta, play_fmt_t * restrict dst, const int dim_M, const int dim_N)
{
    float sum;

    if (alpha == 0) {
        if (beta == 0)
            vector_set_all(dst, 0, dim_N);
        else if (beta == ONE_f)
            vector_memcpy(vec_y, dst, dim_N);
        else
            vector_scale(vec_y, beta, dst, dim_N);
        return 0;
    }

    for (int n = 0; n < dim_N; n++) {
        sum = 0;
        for (int m = 0; m < dim_M; m++)
            sum += mat[m * dim_N + n] * vec_x[m];
        dst[n] = alpha * sum + beta * vec_y[n];
    }

    return 0;
}

#endif  /* CLUSTER */

int linalg_gemv_trans_impl(const play_fmt_t * restrict mat, const play_fmt_t * restrict vec_x, const play_fmt_t * restrict vec_y, const play_fmt_t alpha, const play_fmt_t beta, play_fmt_t * restrict dst, const int dim_M, const int dim_N)
{
    int ret;

#ifdef  CLUSTER
    ret = linalg_gemv_trans_pulp_open_cluster(mat, vec_x, vec_y, alpha, beta, dst, dim_M, dim_N);
#else   /* CLUSTER */
    ret = linalg_gemv_trans_pulp_open_fc(mat, vec_x, vec_y, alpha, beta, dst, dim_M, dim_N);
#endif  /* CLUSTER */

    return ret;
}
