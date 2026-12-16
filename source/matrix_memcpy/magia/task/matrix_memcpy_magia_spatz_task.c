#include "tile.h"

#include "matrix_memcpy_params.h"

int matrix_memcpy_magia_spatz_task()
{
    volatile matrix_memcpy_params_t *params;
    size_t avl;
    size_t vl;

    const float *p_src;
    float *p_dst;

    params = (volatile matrix_memcpy_params_t *) mmio32(SPATZ_DATA);
    avl = params->dim_M * params->dim_N;
    p_src = params->src;
    p_dst = params->dst;

    for (; avl > 0; avl -= vl) {
        asm volatile ("vsetvli %0, %1, e32, m8, ta, ma" : "=r"(vl) : "r"(avl));

        asm volatile ("vle32.v v0, (%0)" :: "r"(p_src));

        asm volatile ("vmv.v.v v8, v0");

        asm volatile ("vse32.v v8, (%0)" :: "r"(p_dst));

        p_src += vl;
        p_dst += vl;
    }

    return 0;
}
