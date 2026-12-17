#include "internal/arch_interface.h"
#include "play.h"

#include "snrt.h"
#include "printf.h"

static int hello_world_spatz()
{
    int id;

    id = snrt_cluster_core_idx();
    printf("Hello world from Spatz core %d =D\n", id);

#if NUM_CC > 1
    snrt_cluster_hw_barrier();
#endif

    return 0;
}

int hello_world_impl()
{
    return hello_world_spatz();
}
