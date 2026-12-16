#include "tile.h"

#include "vector_dot_params.h"

int vector_dot_magia_spatz_task()
{
    volatile vector_dot_params_t *params;
    float ZERO_f = 0.0f;

    const float *a;
    const float *b;
    float *dst;

    size_t original_avl;
    size_t avl;
    size_t vl;

    params = (volatile vector_dot_params_t *) mmio32(SPATZ_DATA);
    original_avl = params->len;
    avl = params->len;
    a = params->src_a;
    b = params->src_b;
    dst = params->dst;

    asm volatile ("vsetvli %0, %1, e32, m8, ta, ma" : "=r"(vl) : "r"(avl));
    asm volatile ("vfmv.v.f v0, %0" :: "f"(ZERO_f));
    asm volatile ("vfmv.v.f v24, %0" :: "f"(ZERO_f));

    for (; avl > 0; avl -= vl) {
        asm volatile ("vsetvli %0, %1, e32, m8, ta, ma" : "=r"(vl) : "r"(avl));
        asm volatile ("vle32.v v8, (%0)" :: "r"(a));
        asm volatile ("vle32.v v16, (%0)" :: "r"(b));
        asm volatile ("vfmacc.vv v24, v8, v16");

        a += vl;
        b += vl;
    }

    asm volatile ("vsetvli %0, %1, e32, m8, ta, ma" : "=r"(vl) : "r"(original_avl));
    asm volatile ("vfredsum.vs v0, v24, v0");
    asm volatile ("vfmv.f.s %0, v0" : "=f"(*dst));

    return 0;
}
