#include "tile.h"

#include "vector_min_params.h"

int vector_min_magia_spatz_task()
{
    volatile vector_min_params_t *params;
    const float *p_src;
    float *min;
    size_t avl;
    size_t vl;

    params = (volatile vector_min_params_t *) mmio32(SPATZ_DATA);
    p_src = params->src;
    min = params->min;
    avl = params->len;

    asm volatile ("vsetvli %0, %1, e32, m8, ta, ma" : "=r"(vl) : "r"(avl));
    asm volatile ("vfmv.s.f v0, %0" :: "f"(p_src[0]));

    do {
        asm volatile ("vsetvli %0, %1, e32, m8, ta, ma" : "=r"(vl) : "r"(avl));
        asm volatile ("vle32.v v8, (%0)" :: "r"(p_src));
        asm volatile ("vfredmin.vs v0, v8, v0");

        p_src += vl;
        avl -= vl;
    } while (avl > 0);

    asm volatile ("vfmv.f.s %0, v0" : "=f"(*min));

    return 0;
}
