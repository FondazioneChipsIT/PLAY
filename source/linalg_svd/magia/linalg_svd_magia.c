#include "internal/arch_interface.h"
#include "play.h"

#include "tile.h"

/* The three steps run as the tasks of the sub-kernels, dispatched in sequence by the control core */
int linalg_svd_impl(const play_fmt_t *src, play_fmt_t *dst, play_fmt_t *mat_V, play_fmt_t *vec_S, const int dim_M, const int dim_N)
{
    play_fmt_t *tmp;
    int ret;

    tmp = l1_alloc(dim_N * dim_N * sizeof(play_fmt_t));
    if (tmp == NULL)
        return -1;

    ret = matrix_mul_trans_A(src, src, tmp, dim_M, dim_N, dim_N);
    if (ret)
        return ret;

    ret = linalg_svd_jacobi(tmp, mat_V, vec_S, dim_N);
    if (ret)
        return ret;

    ret = linalg_svd_lsv(src, mat_V, vec_S, dst, dim_M, dim_N);

    return ret;
}
