#include "internal/arch_interface.h"
#include "play.h"

#include "tile.h"
#include "eventunit.h"

#define SPATZ_BINARY_NO_DEFINE
#include "magia_task_bin.h"
#undef  SPATZ_BINARY_NO_DEFINE

#include "matrix_mul_trans_A_params.h"

static void fill_task_params(volatile matrix_mul_trans_A_params_t *params, const play_fmt_t *src_a, const play_fmt_t *src_b, play_fmt_t *dst, const int dim_M, const int dim_N, const int dim_P)
{
    params->src_a = src_a;
    params->src_b = src_b;
    params->dst = dst;
    params->dim_M = dim_M;
    params->dim_N = dim_N;
    params->dim_P = dim_P;
}

#ifdef  CLUSTER

static int offload_task_to_cluster(volatile matrix_mul_trans_A_params_t *params)
{
    int ret;

    pulp_run_task_with_params(MATRIX_MUL_TRANS_A_MAGIA_CLUSTER_TASK, (uint32_t) params);
    eu_pulp_wait(WFE);
    ret = pulp_get_return_value();

    return ret;
}

#else   /* CLUSTER */

static int offload_task_to_spatz(volatile matrix_mul_trans_A_params_t *params)
{
    int ret;

    spatz_run_task_with_params(MATRIX_MUL_TRANS_A_MAGIA_SPATZ_TASK, (uint32_t) params);
    eu_spatz_wait(WFE);
    ret = spatz_get_exit_code();

    return ret;
}

#endif  /* CLUSTER */

int matrix_mul_trans_A_impl(const play_fmt_t *src_a, const play_fmt_t *src_b, play_fmt_t *dst, const int dim_M, const int dim_N, const int dim_P)
{
    volatile matrix_mul_trans_A_params_t params;
    int ret;

    fill_task_params(&params, src_a, src_b, dst, dim_M, dim_N, dim_P);

#ifdef  CLUSTER
    ret = offload_task_to_cluster(&params);
#else   /* CLUSTER */
    ret = offload_task_to_spatz(&params);
#endif  /* CLUSTER */

    return ret;
}
