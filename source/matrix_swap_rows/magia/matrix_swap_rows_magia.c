#include "internal/arch_interface.h"
#include "play.h"

#include "tile.h"
#include "eventunit.h"

#define SPATZ_BINARY_NO_DEFINE
#include "magia_task_bin.h"
#undef  SPATZ_BINARY_NO_DEFINE

#include "matrix_swap_rows_params.h"

static void fill_task_params(volatile matrix_swap_rows_params_t *params, play_fmt_t *mat, const int row_a, const int row_b, const int dim_N)
{
    params->mat = mat;
    params->row_a = row_a;
    params->row_b = row_b;
    params->dim_N = dim_N;
}

#ifdef  CLUSTER

static int offload_task_to_cluster(volatile matrix_swap_rows_params_t *params)
{
    int ret;

    pulp_run_task_with_params(MATRIX_SWAP_ROWS_MAGIA_CLUSTER_TASK, (uint32_t) params);
    eu_pulp_wait(WFE);
    ret = pulp_get_return_value();

    return ret;
}

#else   /* CLUSTER */

static int offload_task_to_spatz(volatile matrix_swap_rows_params_t *params)
{
    int ret;

    spatz_run_task_with_params(MATRIX_SWAP_ROWS_MAGIA_SPATZ_TASK, (uint32_t) params);
    eu_spatz_wait(WFE);
    ret = spatz_get_exit_code();

    return ret;
}

#endif  /* CLUSTER */

int matrix_swap_rows_impl(play_fmt_t *mat, const int row_a, const int row_b, const int dim_N)
{
    volatile matrix_swap_rows_params_t params;
    int ret;

    fill_task_params(&params, mat, row_a, row_b, dim_N);

#ifdef  CLUSTER
    ret = offload_task_to_cluster(&params);
#else   /* CLUSTER */
    ret = offload_task_to_spatz(&params);
#endif  /* CLUSTER */

    return ret;
}
