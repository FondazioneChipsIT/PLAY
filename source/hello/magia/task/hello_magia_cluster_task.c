#include "tile.h"

static void hello_magia_cluster(void *arg)
{
    int id;

    id = cl_core_id();
    cl_eu_team_critical_enter();
    printf("Hello world from tile %d cluster core %d =D\n", cl_tile_id(), id);
    cl_eu_team_critical_exit();

#if NUM_CORES > 1
    cl_eu_team_barrier();
#endif
}

int hello_magia_cluster_task(void *params)
{
    cl_eu_team_fork(NUM_CORES, hello_magia_cluster, params);

    return 0;
}
