#include "tile.h"

#include "vector_scale_params.h"

int vector_scale_magia_spatz_task()
{
    volatile vector_scale_params_t *params;
    size_t avl;
    size_t vl;

    const float *p_src;
    float *p_dst;
    float val;

    params = (volatile vector_scale_params_t *) mmio32(SPATZ_DATA);
    avl = params->len;
    p_src = params->src;
    val = params->val;
    p_dst = params->dst;

    for (; avl > 0; avl -= vl) {
        asm volatile ("vsetvli %0, %1, e32, m8, ta, ma" : "=r"(vl) : "r"(avl));

        asm volatile ("vle32.v v0, (%0)" :: "r"(p_src));

        asm volatile ("vfmul.vf v8, v0, %0" :: "f"(val));

        asm volatile ("vse32.v v8, (%0)" :: "r"(p_dst));

        p_src += vl;
        p_dst += vl;
    }

    return 0;
}
