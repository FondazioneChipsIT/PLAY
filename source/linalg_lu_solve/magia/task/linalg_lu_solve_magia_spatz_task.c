#include "tile.h"

#include "linalg_lu_solve_params.h"

int linalg_lu_solve_magia_spatz_task()
{
    volatile linalg_lu_solve_params_t *params;
    const float *mat;
    const float *vec;
    const int *perm;
    float *result;
    float *y;
    int dim_M;
    int dim_N;

    float ZERO_f = 0.0f;

    size_t original_avl;
    size_t avl;
    size_t vl;

    const float *p_mat;
    float *p_result;
    float *p_y;

    int perm_idx;
    float sum;

    params = (volatile linalg_lu_solve_params_t *) mmio32(SPATZ_DATA);
    mat = params->mat;
    vec = params->vec;
    perm = params->perm;
    result = params->result;
    y = params->y;
    dim_M = params->dim_M;
    dim_N = params->dim_N;

    /* Forward substitution (L * y = perm * v) */
    for (int m = 0; m < dim_M; m++) {
        p_mat = mat + m * dim_N;
        p_y = y;

        original_avl = m;
        avl = m;

        perm_idx = perm[m];
        sum = 0;

        if (m != 0) {
            asm volatile ("vsetvli %0, %1, e32, m8, ta, ma" : "=r"(vl) : "r"(avl));
            asm volatile ("vfmv.v.f v16, %0" :: "f"(ZERO_f));
            asm volatile ("vfmv.v.f v24, %0" :: "f"(ZERO_f));

            for (; avl > 0; avl -= vl) {
                asm volatile ("vsetvli %0, %1, e32, m8, ta, ma" : "=r"(vl) : "r"(avl));

                asm volatile ("vle32.v v0, (%0)" :: "r"(p_mat));
                asm volatile ("vle32.v v8, (%0)" :: "r"(p_y));

                asm volatile ("vfmacc.vv v16, v0, v8");

                p_mat += vl;
                p_y += vl;
            }

            asm volatile ("vsetvli %0, %1, e32, m8, ta, ma" : "=r"(vl) : "r"(original_avl));
            asm volatile ("vfredsum.vs v24, v16, v24");

            asm volatile ("vfmv.f.s %0, v24" : "=f"(sum));
        }

        y[m] = vec[perm_idx] - sum;
    }

    for (int m = (dim_M - 1); m >= 0; m--) {
        p_mat = mat + m * dim_N + (m + 1);
        p_result = result + (m + 1);

        original_avl = dim_N - (m + 1);
        avl = original_avl;

        sum = 0;

        if (avl != 0) {
            asm volatile ("vsetvli %0, %1, e32, m8, ta, ma" : "=r"(vl) : "r"(avl));
            asm volatile ("vfmv.v.f v16, %0" :: "f"(ZERO_f));
            asm volatile ("vfmv.v.f v24, %0" :: "f"(ZERO_f));

            for (; avl > 0; avl -= vl) {
                asm volatile ("vsetvli %0, %1, e32, m8, ta, ma" : "=r"(vl) : "r"(avl));

                asm volatile ("vle32.v v8, (%0)" :: "r"(p_result));
                asm volatile ("vle32.v v0, (%0)" SPATZ_VLD_FENCE :: "r"(p_mat));

                asm volatile ("vfmacc.vv v16, v0, v8");

                p_result += vl;
                p_mat += vl;
            }

            asm volatile ("vsetvli %0, %1, e32, m8, ta, ma" : "=r"(vl) : "r"(original_avl));
            asm volatile ("vfredsum.vs v24, v16, v24");

            asm volatile ("vfmv.f.s %0, v24" : "=f"(sum));
        }

        result[m] = (y[m] - sum) / mat[m * dim_N + m];
    }

    return 0;
}
