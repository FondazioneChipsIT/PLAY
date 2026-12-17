#include "tile.h"

#include "matrix_swap_rows_params.h"

int matrix_swap_rows_magia_spatz_task()
{
    volatile matrix_swap_rows_params_t *params;
    size_t avl;
    size_t vl;

    float *mat_row_a;
    float *mat_row_b;

    params = (volatile matrix_swap_rows_params_t *) mmio32(SPATZ_DATA);
    mat_row_a = params->mat + (params->row_a * params->dim_N);
    mat_row_b = params->mat + (params->row_b * params->dim_N);
    avl = params->dim_N;

    for (; avl > 0; avl -= vl) {
        asm volatile ("vsetvli %0, %1, e32, m8, ta, ma" : "=r"(vl) : "r"(avl));

        asm volatile ("vle32.v v0, (%0)" :: "r"(mat_row_a));
        asm volatile ("vle32.v v8, (%0)" :: "r"(mat_row_b));

        asm volatile ("vse32.v v0, (%0)" :: "r"(mat_row_b));
        asm volatile ("vse32.v v8, (%0)" :: "r"(mat_row_a));

        mat_row_a += vl;
        mat_row_b += vl;
    }

    return 0;
}
