#include "internal/arch_interface.h"
#include "play.h"

#include "tile.h"
#include "eventunit.h"

#define SPATZ_BINARY_NO_DEFINE
#include "magia_task_bin.h"
#undef  SPATZ_BINARY_NO_DEFINE

#ifdef  CLUSTER

static int offload_task_to_cluster()
{
    int ret;

    pulp_run_task(HELLO_MAGIA_CLUSTER_TASK);
    eu_pulp_wait(WFE);
    ret = pulp_get_return_value();

    return ret;
}

#else   /* CLUSTER */

static int offload_task_to_spatz()
{
    int ret;

    spatz_run_task(HELLO_MAGIA_SPATZ_TASK);
    eu_spatz_wait(WFE);
    ret = spatz_get_exit_code();

    return ret;
}

#endif  /* CLUSTER */

int hello_world_impl()
{
    int ret;

#ifdef  CLUSTER
    ret = offload_task_to_cluster();
#else   /* CLUSTER */
    ret = offload_task_to_spatz();
#endif  /* CLUSTER */

    return ret;
}
