#include "tile.h"

#include "matrix_trans_params.h"

int matrix_trans_magia_spatz_task()
{
    volatile matrix_trans_params_t *params;
    const float *src;
    float *dst;
    int dim_M;
    int dim_N;

    size_t stride;
    size_t avl;
    size_t vl;

    const float *row_src;
    float *col_dst;

    params = (volatile matrix_trans_params_t *) mmio32(SPATZ_DATA);
    src = params->src;
    dst = params->dst;
    dim_M = params->dim_M;
    dim_N = params->dim_N;

    stride = dim_M * sizeof(float);

    for (int m = 0; m < dim_M; m++) {
        row_src = src + (m * dim_N);
        col_dst = dst + m;
        avl = dim_N;

        for (; avl > 0; avl -= vl) {
            asm volatile ("vsetvli %0, %1, e32, m8, ta, ma" : "=r"(vl) : "r"(avl));
            asm volatile ("vle32.v v0, (%0)" :: "r"(row_src));
            asm volatile ("vsse32.v v0, (%0), %1" :: "r"(col_dst), "r"(stride));

            row_src += vl;
            col_dst += vl * dim_M;
        }
    }

    return 0;
}
