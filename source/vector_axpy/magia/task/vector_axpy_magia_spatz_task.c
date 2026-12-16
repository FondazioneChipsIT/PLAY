#include "tile.h"

#include "vector_axpy_params.h"

int vector_axpy_magia_spatz_task()
{
    volatile vector_axpy_params_t *params;
    size_t avl;
    size_t vl;

    const float *a;
    const float *b;
    float alpha;
    float *d;

    params = (volatile vector_axpy_params_t *) mmio32(SPATZ_DATA);
    avl = params->len;
    a = params->src_a;
    b = params->src_b;
    alpha = params->alpha;
    d = params->dst;

    for (; avl > 0; avl -= vl) {
        asm volatile ("vsetvli %0, %1, e32, m8, ta, ma" : "=r"(vl) : "r"(avl));

        asm volatile ("vle32.v v0, (%0)" :: "r"(a));
        asm volatile ("vle32.v v8, (%0)" :: "r"(b));

        asm volatile ("vfmul.vf v16, v0, %0" :: "f"(alpha));
        asm volatile ("vfadd.vv v24, v16, v8");

        asm volatile ("vse32.v v24, (%0)" :: "r"(d));

        a += vl;
        b += vl;
        d += vl;
    }

    return 0;
}
