#include "tile.h"

#include "vector_set_all_params.h"

int vector_set_all_magia_spatz_task()
{
    volatile vector_set_all_params_t *params;
    const float *v;
    float val;
    size_t avl;
    size_t vl;

    params = (volatile vector_set_all_params_t *) mmio32(SPATZ_DATA);
    v = params->vec;
    val = params->val;
    avl = params->len;

    asm volatile ("vsetvli %0, %1, e32, m8, ta, ma" : "=r"(vl) : "r"(avl));
    asm volatile ("vfmv.v.f v0, %0" :: "f"(val));

    for (; avl > 0; avl -= vl) {
        asm volatile ("vsetvli %0, %1, e32, m8, ta, ma" : "=r"(vl) : "r"(avl));
        asm volatile ("vse32.v v0, (%0)" :: "r"(v));

        v += vl;
    }

    return 0;
}
