#include "tile.h"

#include "linalg_gemv_params.h"

static inline void vector_set_all_spatz(float *vec, const float val, const int len)
{
    size_t avl;
    size_t vl;

    float *v;

    avl = len;
    v = vec;

    asm volatile ("vsetvli %0, %1, e32, m8, ta, ma" : "=r"(vl) : "r"(avl));
    asm volatile ("vfmv.v.f v0, %0" :: "f"(val));

    for (; avl > 0; avl -= vl) {
        asm volatile ("vsetvli %0, %1, e32, m8, ta, ma" : "=r"(vl) : "r"(avl));
        asm volatile ("vse32.v v0, (%0)" :: "r"(v));

        v += vl;
    }
}

static inline void vector_memcpy_spatz(const float *src, float *dst, const int len)
{
    size_t avl;
    size_t vl;

    const float *p_src;
    float *p_dst;

    avl = len;
    p_src = src;
    p_dst = dst;

    for (; avl > 0; avl -= vl) {
        asm volatile ("vsetvli %0, %1, e32, m8, ta, ma" : "=r"(vl) : "r"(avl));

        asm volatile ("vle32.v v0, (%0)" :: "r"(p_src));

        asm volatile ("vse32.v v0, (%0)" :: "r"(p_dst));

        p_src += vl;
        p_dst += vl;
    }
}

static inline void vector_scale_spatz(const float *src, const float val, float *dst, const int len)
{
    size_t avl;
    size_t vl;

    const float *p_src;
    float *p_dst;

    avl = len;
    p_src = src;
    p_dst = dst;

    for (; avl > 0; avl -= vl) {
        asm volatile ("vsetvli %0, %1, e32, m8, ta, ma" : "=r"(vl) : "r"(avl));

        asm volatile ("vle32.v v0, (%0)" :: "r"(p_src));

        asm volatile ("vfmul.vf v8, v0, %0" :: "f"(val));

        asm volatile ("vse32.v v8, (%0)" :: "r"(p_dst));

        p_src += vl;
        p_dst += vl;
    }
}

int linalg_gemv_magia_spatz_task()
{
    volatile linalg_gemv_params_t *params;
    const float *mat;
    const float *vec_x;
    const float *vec_y;
    float alpha;
    float beta;
    float *dst;
    int dim_M;
    int dim_N;

    float ZERO_f = 0.0f;
    float ONE_f = 1.0f;

    const float *col_m;
    const float *p_mat;
    float *p_dst;
    float elem_x;

    size_t stride;
    size_t avl;
    size_t vl;
    params = (volatile linalg_gemv_params_t *) mmio32(SPATZ_DATA);
    mat = params->mat;
    vec_x = params->vec_x;
    vec_y = params->vec_y;
    alpha = params->alpha;
    beta = params->beta;
    dst = params->dst;
    dim_M = params->dim_M;
    dim_N = params->dim_N;

    if (alpha == ZERO_f) {
        if (beta == ZERO_f)
            vector_set_all_spatz(dst, ZERO_f, dim_M);
        else if (beta == ONE_f)
            vector_memcpy_spatz(vec_y, dst, dim_M);
        else
            vector_scale_spatz(vec_y, beta, dst, dim_M);
        return 0;
    }

    if (beta == ZERO_f)
        vector_set_all_spatz(dst, ZERO_f, dim_M);
    else if (beta == ONE_f)
        vector_memcpy_spatz(vec_y, dst, dim_M);
    else
        vector_scale_spatz(vec_y, beta, dst, dim_M);

    avl = dim_M;
    p_dst = dst;
    p_mat = mat;
    stride = dim_N * sizeof(float);

    for (; avl > 0; avl -= vl) {
        asm volatile ("vsetvli %0, %1, e32, m8, ta, ma" : "=r"(vl) : "r"(avl));
        asm volatile ("vfmv.v.f v0, %0" :: "f"(ZERO_f));
        asm volatile ("vle32.v v24, (%0)" :: "r"(p_dst));

        for (int n = 0; n < dim_N; n++) {
            col_m = p_mat + n;
            elem_x = vec_x[n];

            asm volatile ("vlse32.v v8, (%0), %1" SPATZ_VLD_FENCE :: "r"(col_m), "r"(stride));
            asm volatile ("vfmacc.vf v0, %0, v8" :: "f"(elem_x));
        }

        asm volatile ("vfmul.vf v0, v0, %0" :: "f"(alpha));
        asm volatile ("vfadd.vv v0, v24, v0");
        asm volatile ("vse32.v v0, (%0)" :: "r"(p_dst));

        p_dst += vl;
        p_mat += vl * dim_N;
    }

    return 0;
}
