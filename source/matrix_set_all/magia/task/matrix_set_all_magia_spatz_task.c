#include "tile.h"

#include "matrix_set_all_params.h"

int matrix_set_all_magia_spatz_task()
{
    volatile matrix_set_all_params_t *params;
    size_t avl;
    size_t vl;
    float *m;
    float val;

    params = (volatile matrix_set_all_params_t *) mmio32(SPATZ_DATA);
    avl = params->dim_M * params->dim_N;
    m = params->mat;
    val = params->val;

    asm volatile ("vsetvli %0, %1, e32, m8, ta, ma" : "=r"(vl) : "r"(avl));
    asm volatile ("vfmv.v.f v0, %0" :: "f"(val));

    for (; avl > 0; avl -= vl) {
        asm volatile ("vsetvli %0, %1, e32, m8, ta, ma" : "=r"(vl) : "r"(avl));
        asm volatile ("vse32.v v0, (%0)" :: "r"(m));

        m += vl;
    }

    return 0;
}
