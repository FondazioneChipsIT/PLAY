#include "tile.h"

#include "vector_offset_params.h"

int vector_offset_magia_spatz_task()
{
    volatile vector_offset_params_t *params;
    size_t avl;
    size_t vl;

    const float *p_src;
    float *p_dst;
    float offset;

    params = (volatile vector_offset_params_t *) mmio32(SPATZ_DATA);
    avl = params->len;
    p_src = params->src;
    offset = params->offset;
    p_dst = params->dst;

    for (; avl > 0; avl -= vl) {
        asm volatile ("vsetvli %0, %1, e32, m8, ta, ma" : "=r"(vl) : "r"(avl));

        asm volatile ("vle32.v v0, (%0)" :: "r"(p_src));

        asm volatile ("vfadd.vf v8, v0, %0" :: "f"(offset));

        asm volatile ("vse32.v v8, (%0)" :: "r"(p_dst));

        p_src += vl;
        p_dst += vl;
    }

    return 0;
}
