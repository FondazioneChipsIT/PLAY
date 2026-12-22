#include "internal/arch_interface.h"
#include "play.h"

#include "tile.h"
#include "eventunit.h"

#define SPATZ_BINARY_NO_DEFINE
#include "magia_task_bin.h"
#undef  SPATZ_BINARY_NO_DEFINE

#include "linalg_svd_jacobi_params.h"

static int fill_task_params(volatile linalg_svd_jacobi_params_t *params, play_fmt_t *mat, play_fmt_t *mat_V, play_fmt_t *vec_S, const int dim_M)
{
    params->mat = mat;
    params->mat_V = mat_V;
    params->vec_S = vec_S;
    params->dim_M = dim_M;
#ifdef  CLUSTER
    params->ret = 0;
    params->rot = l1_alloc(4 * ((dim_M + 1) / 2) * sizeof(float));
    if (params->rot == NULL)
        return -1;
#endif  /* CLUSTER */

    return 0;
}

#ifdef  CLUSTER

static int offload_task_to_cluster(volatile linalg_svd_jacobi_params_t *params)
{
    int ret;

    pulp_run_task_with_params(LINALG_SVD_JACOBI_MAGIA_CLUSTER_TASK, (uint32_t) params);
    eu_pulp_wait(WFE);
    ret = pulp_get_return_value();

    return ret;
}

#else   /* CLUSTER */

static int offload_task_to_spatz(volatile linalg_svd_jacobi_params_t *params)
{
    int ret;

    spatz_run_task_with_params(LINALG_SVD_JACOBI_MAGIA_SPATZ_TASK, (uint32_t) params);
    eu_spatz_wait(WFE);
    ret = spatz_get_exit_code();

    return ret;
}

#endif  /* CLUSTER */

int linalg_svd_jacobi_impl(play_fmt_t *mat, play_fmt_t *mat_V, play_fmt_t *vec_S, const int dim_M)
{
    volatile linalg_svd_jacobi_params_t params;
    int ret;

    ret = fill_task_params(&params, mat, mat_V, vec_S, dim_M);
    if (ret)
        return ret;

#ifdef  CLUSTER
    ret = offload_task_to_cluster(&params);
#else   /* CLUSTER */
    ret = offload_task_to_spatz(&params);
#endif  /* CLUSTER */

    return ret;
}
