#include "internal/arch_interface.h"
#include "play.h"

#include "pmsis.h"

#ifdef  CLUSTER

static PI_L1 float ONE_f = 1.0f;

#ifdef PLAY_PACKED

static int linalg_gemv_pulp_open_cluster(const play_fmt_t * restrict mat, const play_fmt_t * restrict vec_x, const play_fmt_t * restrict vec_y, const play_fmt_t alpha, const play_fmt_t beta, play_fmt_t * restrict dst, const int dim_M, const int dim_N)
{
    const play_fmt_packed_t * restrict vec_x_packed;
    const play_fmt_packed_t * restrict mat_packed;
    play_fmt_packed_t sum_packed1;
    play_fmt_packed_t sum_packed2;
    int row_start;
    int row_end;
    int num_ops;
    play_fmt_t sum;
    int block;
    int left;
    int ops;
    int id;
    int m;

    if (alpha == 0) {
        if (beta == 0)
            vector_set_all(dst, 0, dim_M);
        else if (beta == ONE_f)
            vector_memcpy(vec_y, dst, dim_M);
        else
            vector_scale(vec_y, beta, dst, dim_M);
        return 0;
    }

    id = pi_core_id();
    block = dim_M / NUM_CORES;
    left = dim_M % NUM_CORES;
    row_start = id * block + (id < left ? id : left);
    row_end = row_start + block + (id < left ? 1 : 0);
    num_ops = dim_N / 4;

    for (m = row_start; m < row_end; m++) {
        mat_packed = (const play_fmt_packed_t *) &mat[m * dim_N];
        vec_x_packed = (const play_fmt_packed_t *) vec_x;
        sum_packed1[0] = 0;
        sum_packed1[1] = 0;
        sum_packed2[0] = 0;
        sum_packed2[1] = 0;
        for (ops = 0; ops < num_ops; ops++) {
            sum_packed1 += mat_packed[0] * vec_x_packed[0];
            sum_packed2 += mat_packed[1] * vec_x_packed[1];
            mat_packed += 2;
            vec_x_packed += 2;
        }
        if ((dim_N % 4) >= 2)
            sum_packed1 += mat_packed[0] * vec_x_packed[0];

        sum_packed1 += sum_packed2;
        sum = sum_packed1[0] + sum_packed1[1];
        if (dim_N % 2)
            sum += mat[m * dim_N + (dim_N - 1)] * vec_x[dim_N - 1];
        dst[m] = alpha * sum + beta * vec_y[m];
    }

#if NUM_CORES > 1
    pi_cl_team_barrier();
#endif

    return 0;
}

#else   /* PLAY_PACKED */

static int linalg_gemv_pulp_open_cluster(const play_fmt_t * restrict mat, const play_fmt_t * restrict vec_x, const play_fmt_t * restrict vec_y, const play_fmt_t alpha, const play_fmt_t beta, play_fmt_t * restrict dst, const int dim_M, const int dim_N)
{
    int row_start;
    int rows_quad;
    int row_end;
    int block;
    int left;
    int id;
    int m, n;

    if (alpha == 0) {
        if (beta == 0)
            vector_set_all(dst, 0, dim_M);
        else if (beta == ONE_f)
            vector_memcpy(vec_y, dst, dim_M);
        else
            vector_scale(vec_y, beta, dst, dim_M);
        return 0;
    }

    id = pi_core_id();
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
    pi_cl_team_barrier();
#endif

    return 0;
}

#endif  /* PLAY_PACKED */

#else   /* CLUSTER */

static float ONE_f = 1.0f;

static int linalg_gemv_pulp_open_fc(const play_fmt_t * restrict mat, const play_fmt_t * restrict vec_x, const play_fmt_t * restrict vec_y, const play_fmt_t alpha, const play_fmt_t beta, play_fmt_t * restrict dst, const int dim_M, const int dim_N)
{
    float sum;

    if (alpha == 0) {
        if (beta == 0)
            vector_set_all(dst, 0, dim_M);
        else if (beta == ONE_f)
            vector_memcpy(vec_y, dst, dim_M);
        else
            vector_scale(vec_y, beta, dst, dim_M);
        return 0;
    }

    for (int m = 0; m < dim_M; m++) {
        sum = 0;
        for (int n = 0; n < dim_N; n++)
            sum += mat[m * dim_N + n] * vec_x[n];
        dst[m] = alpha * sum + beta * vec_y[m];
    }

    return 0;
}

#endif  /* CLUSTER */

int linalg_gemv_impl(const play_fmt_t * restrict mat, const play_fmt_t * restrict vec_x, const play_fmt_t * restrict vec_y, const play_fmt_t alpha, const play_fmt_t beta, play_fmt_t * restrict dst, const int dim_M, const int dim_N)
{
    int ret;

#ifdef  CLUSTER
    ret = linalg_gemv_pulp_open_cluster(mat, vec_x, vec_y, alpha, beta, dst, dim_M, dim_N);
#else   /* CLUSTER */
    ret = linalg_gemv_pulp_open_fc(mat, vec_x, vec_y, alpha, beta, dst, dim_M, dim_N);
#endif  /* CLUSTER */

    return ret;
}
