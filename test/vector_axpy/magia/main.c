#include <stdbool.h>

#include "data.h"
#include "play.h"
#include "stats.h"
#include "utils.h"

#include "tile.h"
#include "idma.h"
#include "fsync.h"
#include "eventunit.h"
#include "magia_task_bin.h"

#ifdef  ENABLE_LOGGING
#define STR_(x) #x
#define STR(x)  STR_(x)
#ifdef  CLUSTER
static const char compute_unit[] = "PULP Clusters with " STR(NUM_CORES) " cores";
#else   /* CLUSTER */
static const char compute_unit[] = "Spatz";
#endif  /* CLUSTER */
#endif  /* ENABLE_LOGGING */

play_fmt_t result[LEN] __attribute__((aligned(4)));
TILE_BSS play_fmt_t *shard_a;
TILE_BSS play_fmt_t *shard_b;
TILE_BSS play_fmt_t *shard_result;
TILE_BSS int shard_start;
TILE_BSS int shard_len;
TILE_BSS play_fmt_t alpha_val;

static void initialize_vectors()
{
    int elems;
    int left;
    int id;

    id = get_hartid();
    elems = LEN / NUM_HARTS;
    left = LEN % NUM_HARTS;
    shard_start = id * elems + (id < left ? id : left);
    shard_len = elems + (id < left ? 1 : 0);

    shard_a = my_alloc(shard_len * sizeof(play_fmt_t));
    shard_b = my_alloc(shard_len * sizeof(play_fmt_t));
    shard_result = my_alloc(shard_len * sizeof(play_fmt_t));

    alpha_val = scalar;
    idma_memcpy_1d(0, (uint32_t) (vec_a + shard_start), (uint32_t) shard_a, shard_len * sizeof(play_fmt_t));
    eu_idma_wait_a2o(WFE);
    idma_memcpy_1d(0, (uint32_t) (vec_b + shard_start), (uint32_t) shard_b, shard_len * sizeof(play_fmt_t));
    eu_idma_wait_a2o(WFE);
}

static void store_result()
{
    idma_memcpy_1d(1, (uint32_t) (result + shard_start), (uint32_t) shard_result, shard_len * sizeof(play_fmt_t));
    eu_idma_wait_o2a(WFE);
}

static void check_result()
{
    bool test_result;

    if (!is_master_core())
        return;

    test_result = vector_compare(result, expected, LEN);

#ifdef  PRINT_DATA
    vector_print(vec_a, LEN, "src_a");
    vector_print(vec_b, LEN, "src_b");
    scalar_print(alpha_val, "alpha");
    vector_print(result, LEN, "result");
    vector_print(expected, LEN, "expected");
#endif  /* PRINT_DATA */

    printf("INFO | Test %s\n", test_result ? "SUCCESS" : "FAILED");
}

static void run_test()
{
    volatile int len;
    initialize_vectors();
    len = shard_len;
    barrier();

    INIT_STATS();
    START_LOOP_STATS();
    START_STATS();
    vector_axpy(shard_a, shard_b, alpha_val, shard_result, len);
    STOP_STATS();
    END_LOOP_STATS();

    store_result();
    barrier();
    check_result();
}

static int run_test_on_magia()
{
    l1_alloc_init();
    fsync_init();
    idma_init();
    eu_init();
#ifdef  CLUSTER
    pulp_init(PULP_BINARY_START);
#else   /* CLUSTER */
    spatz_init(SPATZ_BINARY_START);
#endif  /* CLUSTER */

    run_test();

#ifndef CLUSTER
    spatz_clk_dis();
#endif  /* CLUSTER */

    return 0;
}

static int test_vector_axpy()
{
    int ret;

#ifdef  ENABLE_LOGGING
    if (is_master_core()) printf("INFO | Running 'vector_axpy' test on MAGIA %dx%d mesh, %s\n", MESH_X_TILES, MESH_Y_TILES, compute_unit);
#endif  /* ENABLE_LOGGING */

    ret = run_test_on_magia();

#ifdef  ENABLE_LOGGING
    if (ret)
        printf("ERROR | Unable to run test on MAGIA tile %d\n", get_hartid());
#endif  /* ENABLE_LOGGING */

    return ret;
}

static int test_kickoff()
{
    int ret;

#ifdef  ENABLE_LOGGING
    if (is_master_core()) printf("\n##################################### VECTOR_AXPY TEST ####################################\n\n");
#endif  /* ENABLE_LOGGING */

    ret = test_vector_axpy();

#ifdef  ENABLE_LOGGING
    if (is_master_core()) printf("\n##########################################################################################\n\n");
#endif  /* ENABLE_LOGGING */

    return ret;
}

int main()
{
    return test_kickoff();
}
