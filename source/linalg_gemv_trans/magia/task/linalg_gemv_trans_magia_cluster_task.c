#include "tile.h"

#include "linalg_gemv_trans_params.h"

static inline void vector_set_all_cluster(float *vec, const float val, const int len)
{
    int rem_ops;
    int tot_ops;
    int block;
    int start;
    int left;
    int end;
    int op;
    int id;
    int i;

    id = cl_core_id();
    block = len / NUM_CORES;
    left = len % NUM_CORES;
    start = id * block + (id < left ? id : left);
    end = start + block + (id < left ? 1 : 0);
    tot_ops = (end - start) / 2;
    rem_ops = tot_ops % 2;
    i = start;
    op = 0;

    do {
        int idx1, idx2;

        idx1 = i;
        idx2 = i + 1;

        vec[idx1] = val;
        vec[idx2] = val;

        i += 2;
        op++;
    } while (op < tot_ops);

    if (rem_ops)
        vec[end - 1] = val;

#if NUM_CORES > 1
    cl_eu_team_barrier();
#endif
}

static inline void vector_memcpy_cluster(const float *src, float *dst, const int len)
{
    int rem_ops;
    int tot_ops;
    int block;
    int start;
    int left;
    int end;
    int op;
    int id;
    int i;

    id = cl_core_id();
    block = len / NUM_CORES;
    left = len % NUM_CORES;
    start = id * block + (id < left ? id : left);
    end = start + block + (id < left ? 1 : 0);
    tot_ops = (end - start) / 2;
    rem_ops = tot_ops % 2;
    i = start;
    op = 0;

    do {
        int idx1, idx2;
        float src1, src2;

        idx1 = i;
        idx2 = i + 1;
        src1 = src[idx1];
        src2 = src[idx2];

        dst[idx1] = src1;
        dst[idx2] = src2;

        i += 2;
        op++;
    } while (op < tot_ops);

    if (rem_ops)
        dst[end - 1] = src[end - 1];

#if NUM_CORES > 1
    cl_eu_team_barrier();
#endif
}

static inline void vector_scale_cluster(const float *src, const float val, float *dst, const int len)
{
    int rem_ops;
    int tot_ops;
    int block;
    int start;
    int left;
    int end;
    int op;
    int id;
    int i;

    id = cl_core_id();
    block = len / NUM_CORES;
    left = len % NUM_CORES;
    start = id * block + (id < left ? id : left);
    end = start + block + (id < left ? 1 : 0);
    tot_ops = (end - start) / 2;
    rem_ops = tot_ops % 2;
    i = start;
    op = 0;

    do {
        int idx1, idx2;
        float src1, src2;

        idx1 = i;
        idx2 = i + 1;
        src1 = src[idx1];
        src2 = src[idx2];

        dst[idx1] = src1 * val;
        dst[idx2] = src2 * val;

        i += 2;
        op++;
    } while (op < tot_ops);

    if (rem_ops)
        dst[end - 1] = src[end - 1] * val;

#if NUM_CORES > 1
    cl_eu_team_barrier();
#endif
}

static inline void mat_vec_mul(const float *mat, const float *vec_x, const int n, const int dim_M, const int dim_N, float *sum1, float *sum2)
{
    int num_ops;
    int ops;
    int m;

    m = 0;
    ops = 0;
    *sum1 = 0;
    *sum2 = 0;
    num_ops = dim_M / 2;
    do {
        float mat1, mat2;
        float vec1, vec2;

        mat1 = mat[m * dim_N + n];
        mat2 = mat[(m + 1) * dim_N + n];
        vec1 = vec_x[m];
        vec2 = vec_x[m + 1];

        *sum1 += mat1 * vec1;
        *sum2 += mat2 * vec2;

        m += 2;
        ops++;
    } while (ops < num_ops);
}

static void linalg_gemv_trans_magia_cluster(void *arg)
{
    volatile linalg_gemv_trans_params_t *params;
    const float *mat;
    const float *vec_x;
    const float *vec_y;
    float alpha;
    float beta;
    float *dst;
    int dim_M;
    int dim_N;

    const float ZERO_f = 0.0f;
    const float ONE_f = 1.0f;
    int row_start;
    int row_end;
    int rem_ops;
    float sum1;
    float sum2;
    int block;
    int left;
    int id;
    int n;

    params = arg;
    mat = params->mat;
    vec_x = params->vec_x;
    vec_y = params->vec_y;
    alpha = params->alpha;
    beta = params->beta;
    dst = params->dst;
    dim_M = params->dim_M;
    dim_N = params->dim_N;

    if (alpha == ZERO_f) {
        if (beta == ZERO_f)
            vector_set_all_cluster(dst, ZERO_f, dim_N);
        else if (beta == ONE_f)
            vector_memcpy_cluster(vec_y, dst, dim_N);
        else
            vector_scale_cluster(vec_y, beta, dst, dim_N);
        return;
    }

    id = cl_core_id();
    block = dim_N / NUM_CORES;
    left = dim_N % NUM_CORES;
    row_start = id * block + (id < left ? id : left);
    row_end = row_start + block + (id < left ? 1 : 0);
    rem_ops = dim_M % 2;

    n = row_start;
    if (rem_ops) {
        /* loop unroll will have leftovers */
        do {
            mat_vec_mul(mat, vec_x, n, dim_M, dim_N, &sum1, &sum2);
            /* leftover */
            sum1 += mat[(dim_M - 1) * dim_N + n] * vec_x[dim_M - 1];
            dst[n] = alpha * (sum1 + sum2) + beta * vec_y[n];
            n++;
        } while (n < row_end);

    } else {
        /* loop unroll will NOT have leftovers */
        do {
            mat_vec_mul(mat, vec_x, n, dim_M, dim_N, &sum1, &sum2);
            dst[n] = alpha * (sum1 + sum2) + beta * vec_y[n];
            n++;
        } while (n < row_end);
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
