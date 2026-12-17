#include "tile.h"

#include "matrix_mul_params.h"

static void matrix_mul_magia_cluster(void *arg)
{
    volatile matrix_mul_params_t *params;
    const float *src_a;
    const float *src_b;
    float *dst;
    int dim_M;
    int dim_N;
    int dim_P;

    int row_start;
    int row_end;
    int m, n, p;
    int num_ops;
    int rem_ops;
    float sum1;
    float sum2;
    int block;
    int left;
    int id;

    params = arg;
    src_a = params->src_a;
    src_b = params->src_b;
    dst = params->dst;
    dim_M = params->dim_M;
    dim_N = params->dim_N;
    dim_P = params->dim_P;

    id = cl_core_id();
    block = dim_M / NUM_CORES;
    left = dim_M % NUM_CORES;
    row_start = id * block + (id < left ? id : left);
    row_end = row_start + block + (id < left ? 1 : 0);

    rem_ops = dim_N % 2;
    m = row_start;
    do {
        p = 0;
        do {
            num_ops = dim_N / 2;
            sum1 = 0;
            sum2 = 0;
            n = 0;
            do {
                float src_a1, src_a2;
                float src_b1, src_b2;

                src_a1 = src_a[m * dim_N + n];
                src_a2 = src_a[m * dim_N + (n + 1)];
                src_b1 = src_b[n * dim_P + p];
                src_b2 = src_b[(n + 1) * dim_P + p];

                sum1 += src_a1 * src_b1;
                sum2 += src_a2 * src_b2;

                n += 2;
                num_ops--;
            } while (num_ops > 0);

            dst[m * dim_P + p] = sum1 + sum2;
            p++;
        } while (p < dim_P);

        m++;
    } while (m < row_end);

    if (rem_ops) {
        m = row_start;
        do {
            p = 0;
            do {
                float a;
                float b;

                a = src_a[m * dim_N + (dim_N - 1)];
                b = src_b[(dim_N - 1) * dim_P + p];

                dst[m * dim_P + p] += a * b;
                p++;
            } while (p < dim_P);
            m++;
        } while (m < row_end);
    }

#if NUM_CORES > 1
    cl_eu_team_barrier();
#endif
}

int matrix_mul_magia_cluster_task(void *params)
{
    cl_eu_team_fork(NUM_CORES, matrix_mul_magia_cluster, params);

    return 0;
}
