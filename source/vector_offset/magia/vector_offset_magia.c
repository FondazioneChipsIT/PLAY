#include "internal/arch_interface.h"
#include "play.h"

#include "tile.h"
#include "eventunit.h"

#define SPATZ_BINARY_NO_DEFINE
#include "magia_task_bin.h"
#undef  SPATZ_BINARY_NO_DEFINE

#include "vector_offset_params.h"

static void fill_task_params(volatile vector_offset_params_t *params, const play_fmt_t *src, const play_fmt_t offset, play_fmt_t *dst, const int len)
{
    params->src = src;
    params->offset = offset;
    params->dst = dst;
    params->len = len;
}

#ifdef  CLUSTER

static int offload_task_to_cluster(volatile vector_offset_params_t *params)
{
    int ret;

    pulp_run_task_with_params(VECTOR_OFFSET_MAGIA_CLUSTER_TASK, (uint32_t) params);
    eu_pulp_wait(WFE);
    ret = pulp_get_return_value();

    return ret;
}

#else   /* CLUSTER */

static int offload_task_to_spatz(volatile vector_offset_params_t *params)
{
    int ret;

    spatz_run_task_with_params(VECTOR_OFFSET_MAGIA_SPATZ_TASK, (uint32_t) params);
    eu_spatz_wait(WFE);
    ret = spatz_get_exit_code();

    return ret;
}

#endif  /* CLUSTER */

int vector_offset_impl(const play_fmt_t *src, const play_fmt_t offset, play_fmt_t *dst, const int len)
{
    volatile vector_offset_params_t params;
    int ret;

    fill_task_params(&params, src, offset, dst, len);

#ifdef  CLUSTER
    ret = offload_task_to_cluster(&params);
#else   /* CLUSTER */
    ret = offload_task_to_spatz(&params);
#endif  /* CLUSTER */

    return ret;
}
