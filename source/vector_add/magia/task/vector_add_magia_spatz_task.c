#include "tile.h"

#include "vector_add_params.h"

int vector_add_magia_spatz_task()
{
    volatile vector_add_params_t *params;
    size_t avl;
    size_t vl;

    const float *a;
    const float *b;
    float *d;

    params = (volatile vector_add_params_t *) mmio32(SPATZ_DATA);
    avl = params->len;
    a = params->src_a;
    b = params->src_b;
    d = params->dst;

    for (; avl > 0; avl -= vl) {
        asm volatile ("vsetvli %0, %1, e32, m8, ta, ma" : "=r"(vl) : "r"(avl));

        asm volatile ("vle32.v v0, (%0)" :: "r"(a));
        asm volatile ("vle32.v v8, (%0)" :: "r"(b));

        asm volatile("vfadd.vv v16, v0, v8");

        asm volatile("vse32.v v16, (%0)" :: "r"(d));

        a += vl;
        b += vl;
        d += vl;
    }

    return 0;
}
