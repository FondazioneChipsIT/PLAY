#include "internal/arch_interface.h"
#include "play.h"

#include "tile.h"
#include "eventunit.h"

#define SPATZ_BINARY_NO_DEFINE
#include "magia_task_bin.h"
#undef  SPATZ_BINARY_NO_DEFINE

#include "linalg_gemv_trans_params.h"

static void fill_task_params(volatile linalg_gemv_trans_params_t *params, const play_fmt_t *mat, const play_fmt_t *vec_x, const play_fmt_t *vec_y, const play_fmt_t alpha, const play_fmt_t beta, play_fmt_t *dst, const int dim_M, const int dim_N)
{
    params->mat = mat;
    params->vec_x = vec_x;
    params->vec_y = vec_y;
    params->alpha = alpha;
    params->beta = beta;
    params->dst = dst;
    params->dim_M = dim_M;
    params->dim_N = dim_N;
}

#ifdef  CLUSTER

static int offload_task_to_cluster(volatile linalg_gemv_trans_params_t *params)
{
    int ret;

    pulp_run_task_with_params(LINALG_GEMV_TRANS_MAGIA_CLUSTER_TASK, (uint32_t) params);
    eu_pulp_wait(WFE);
    ret = pulp_get_return_value();

    return ret;
}

#else   /* CLUSTER */

static int offload_task_to_spatz(volatile linalg_gemv_trans_params_t *params)
{
    int ret;

    spatz_run_task_with_params(LINALG_GEMV_TRANS_MAGIA_SPATZ_TASK, (uint32_t) params);
    eu_spatz_wait(WFE);
    ret = spatz_get_exit_code();

    return ret;
}

#endif  /* CLUSTER */

int linalg_gemv_trans_impl(const play_fmt_t *mat, const play_fmt_t *vec_x, const play_fmt_t *vec_y, const play_fmt_t alpha, const play_fmt_t beta, play_fmt_t *dst, const int dim_M, const int dim_N)
{
    volatile linalg_gemv_trans_params_t params;
    int ret;

    fill_task_params(&params, mat, vec_x, vec_y, alpha, beta, dst, dim_M, dim_N);

#ifdef  CLUSTER
    ret = offload_task_to_cluster(&params);
#else   /* CLUSTER */
    ret = offload_task_to_spatz(&params);
#endif  /* CLUSTER */

    return ret;
}
