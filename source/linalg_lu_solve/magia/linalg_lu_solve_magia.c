#include "internal/arch_interface.h"
#include "play.h"

#include "tile.h"
#include "eventunit.h"

#define SPATZ_BINARY_NO_DEFINE
#include "magia_task_bin.h"
#undef  SPATZ_BINARY_NO_DEFINE

#include "linalg_lu_solve_params.h"

static int fill_task_params(volatile linalg_lu_solve_params_t *params, const float *mat, const float *vec, const int *perm, float *result, const int dim_M, const int dim_N)
{
    params->mat = mat;
    params->vec = vec;
    params->perm = perm;
    params->result = result;
    params->dim_M = dim_M;
    params->dim_N = dim_N;

    /* No free() in the L1 allocator yet: the scratch vector is leaked */
    params->y = l1_alloc(dim_M * sizeof(float));
    if (params->y == NULL)
        return -1;

    return 0;
}

#ifdef  CLUSTER

static int offload_task_to_cluster(volatile linalg_lu_solve_params_t *params)
{
    int ret;

    pulp_run_task_with_params(LINALG_LU_SOLVE_MAGIA_CLUSTER_TASK, (uint32_t) params);
    eu_pulp_wait(WFE);
    ret = pulp_get_return_value();

    return ret;
}

#else   /* CLUSTER */

static int offload_task_to_spatz(volatile linalg_lu_solve_params_t *params)
{
    int ret;

    spatz_run_task_with_params(LINALG_LU_SOLVE_MAGIA_SPATZ_TASK, (uint32_t) params);
    eu_spatz_wait(WFE);
    ret = spatz_get_exit_code();

    return ret;
}

#endif  /* CLUSTER */

int linalg_lu_solve_impl(const float *mat, const float *vec, const int *perm, float *result, const int dim_M, const int dim_N)
{
    volatile linalg_lu_solve_params_t params;
    int ret;

    ret = fill_task_params(&params, mat, vec, perm, result, dim_M, dim_N);
    if (ret)
        return ret;

#ifdef  CLUSTER
    ret = offload_task_to_cluster(&params);
#else   /* CLUSTER */
    ret = offload_task_to_spatz(&params);
#endif  /* CLUSTER */

    return ret;
}
