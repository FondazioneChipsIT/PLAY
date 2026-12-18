#include "tile.h"

#include "linalg_lu_decomp_params.h"

__attribute__((always_inline)) static int swap_elems(int *vec, const int idx_a, const int idx_b)
{
    int tmp;

    tmp = vec[idx_a];
    vec[idx_a] = vec[idx_b];
    vec[idx_b] = tmp;

    return 0;
}

__attribute__((always_inline)) static int rvv_set_perm_identity(int *vec, const int len)
{
    for (int i = 0; i < len; i++)
        vec[i] = i;

    return 0;
}

__attribute__((always_inline)) static int matrix_swap_rows_spatz(float *mat, const int row_a, const int row_b, const int dim_N)
{
    size_t avl;
    size_t vl;

    float *mat_row_a;
    float *mat_row_b;

    mat_row_a = mat + (row_a * dim_N);
    mat_row_b = mat + (row_b * dim_N);
    avl = dim_N;

    for (; avl > 0; avl -= vl) {
        asm volatile ("vsetvli %0, %1, e32, m8, ta, ma" : "=r"(vl) : "r"(avl));

        asm volatile ("vle32.v v0, (%0)" :: "r"(mat_row_a));
        asm volatile ("vle32.v v8, (%0)" :: "r"(mat_row_b));

        asm volatile ("vse32.v v0, (%0)" :: "r"(mat_row_b));
        asm volatile ("vse32.v v8, (%0)" :: "r"(mat_row_a));

        mat_row_a += vl;
        mat_row_b += vl;
    }

    return 0;
}

__attribute__((always_inline)) static int rvv_gaussian_elimination(float *mat, float factor, const int dim_N, int m, int k)
{
    float *row_m;
    float *row_k;
    size_t avl;
    size_t vl;

    avl = dim_N - (k + 1);
    row_m = mat + (m * dim_N + (k + 1));
    row_k = mat + (k * dim_N + (k + 1));

    for (; avl > 0; avl -= vl) {
        asm volatile ("vsetvli %0, %1, e32, m8, ta, ma" : "=r"(vl) : "r"(avl));

        asm volatile ("vle32.v v0, (%0)" :: "r"(row_m));
        asm volatile ("vle32.v v8, (%0)" SPATZ_VLD_FENCE :: "r"(row_k));

        asm volatile ("vfnmsac.vf v0, %0, v8" :: "f"(factor));

        asm volatile ("vse32.v v0, (%0)" :: "r"(row_m));

        row_m += vl;
        row_k += vl;
    }

    return 0;
}

__attribute__((always_inline)) static int rvv_find_max_val(float *mat, const int dim_M, const int dim_N, int *max_idx, int col)
{
    float ZERO_f = 0.0f;

    size_t stride;
    float *row_m;
    size_t avl;
    size_t vl;
    float max;

    row_m = mat + col * dim_N + col;
    stride = dim_N * sizeof(float);
    avl = dim_M - col;

    asm volatile ("vsetvli %0, %1, e32, m8, ta, ma" : "=r"(vl) : "r"(avl));
    asm volatile ("vfmv.v.f v0, %0" :: "f"(ZERO_f));

    for (; avl > 0; avl -= vl) {
        asm volatile ("vsetvli %0, %1, e32, m8, ta, ma" : "=r"(vl) : "r"(avl));

        asm volatile ("vlse32.v v8, (%0), %1" SPATZ_VLD_FENCE :: "r"(row_m), "r"(stride));

        asm volatile ("vfabs.v v8, v8");
        asm volatile ("vfmax.vv v0, v8, v0");

        row_m += vl * dim_N;
    }

    asm volatile ("vfredmax.vs v0, v0, v0");
    asm volatile ("vfmv.f.s %0, v0" : "=f"(max));

    *max_idx = col;
    for (int m = col; m < dim_M; m++) {
        float val = __builtin_fabs(mat[m * dim_N + col]);
        if (val == max)
            *max_idx = m;
    }

    return 0;
}

int linalg_lu_decomp_magia_spatz_task()
{
    volatile linalg_lu_decomp_params_t *params;
    float *mat;
    int *perm;
    int dim_M;
    int dim_N;

    float factor;
    float pivot;
    int dim_min;
    int row_max;

    params = (volatile linalg_lu_decomp_params_t *) mmio32(SPATZ_DATA);
    mat = params->mat;
    perm = params->perm;
    dim_M = params->dim_M;
    dim_N = params->dim_N;

    rvv_set_perm_identity(perm, dim_M);

    dim_min = dim_M < dim_N ? dim_M : dim_N;
    for (int k = 0; k < dim_min; k++) {

        /* Partial Pivoting */
        rvv_find_max_val(mat, dim_M, dim_N, &row_max, k);

        if (row_max != k) {
            matrix_swap_rows_spatz(mat, k, row_max, dim_N);
            swap_elems(perm, k, row_max);
        }

        /* Gaussian Elimination */
        pivot = mat[k * dim_N + k];
        if (pivot == 0) {
#ifdef  ENABLE_LOGGING
            printf("ERROR | Zero pivot found at position %d during LU decomposition - Matrix is singular\n", k);
#endif  /* ENABLE_LOGGING */
            return -1;
        }

        for (int m = k + 1; m < dim_M; m++) {
            factor = mat[m * dim_N + k] / pivot;
            mat[m * dim_N + k] = factor;

            rvv_gaussian_elimination(mat, factor, dim_N, m, k);
        }
    }

    return 0;
}
