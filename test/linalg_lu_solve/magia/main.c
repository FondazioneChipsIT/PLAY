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

float result[DIM_M] __attribute__((aligned(4)));
TILE_BSS float *tile_mat;
TILE_BSS float *tile_vec;
TILE_BSS int *tile_perm;
TILE_BSS float *tile_result;

static void initialize_data()
{
    tile_mat = my_alloc(DIM_M * DIM_M * sizeof(float));
    tile_vec = my_alloc(DIM_M * sizeof(float));
    tile_perm = my_alloc(DIM_M * sizeof(int));
    tile_result = my_alloc(DIM_M * sizeof(float));

    idma_memcpy_1d(0, (uint32_t) LU, (uint32_t) tile_mat, DIM_M * DIM_M * sizeof(float));
    eu_idma_wait_a2o(WFE);
    idma_memcpy_1d(0, (uint32_t) b, (uint32_t) tile_vec, DIM_M * sizeof(float));
    eu_idma_wait_a2o(WFE);
    idma_memcpy_1d(0, (uint32_t) p, (uint32_t) tile_perm, DIM_M * sizeof(int));
    eu_idma_wait_a2o(WFE);

    for (int m = 0; m < DIM_M; m++)
        tile_result[m] = 0;
}

static void store_result()
{
    if (!is_master_core())
        return;

    idma_memcpy_1d(1, (uint32_t) result, (uint32_t) tile_result, DIM_M * sizeof(float));
    eu_idma_wait_o2a(WFE);
}

static void check_result()
{
    bool test_result;

    if (!is_master_core())
        return;

    test_result = vector_compare(result, expected, DIM_M);

#ifdef  PRINT_DATA
    matrix_print(LU, DIM_M, DIM_M, "mat");
    printf("perm:");
    for (int m = 0; m < DIM_M; m++)
        printf(" %d", p[m]);
    printf("\n");
    vector_print(b, DIM_M, "vec");
    vector_print(result, DIM_M, "result");
    vector_print(expected, DIM_M, "expected");
#endif  /* PRINT_DATA */

    printf("INFO | Test %s\n", test_result ? "SUCCESS" : "FAILED");
}

static void run_test()
{
    volatile int m;
    initialize_data();
    m = DIM_M;
    barrier();

    INIT_STATS();
    START_LOOP_STATS();
    START_STATS();
    linalg_lu_solve(tile_mat, tile_vec, tile_perm, tile_result, m, m);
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

static int test_linalg_lu_solve()
{
    int ret;

#ifdef  ENABLE_LOGGING
    if (is_master_core()) printf("INFO | Running 'linalg_lu_solve' test on MAGIA %dx%d mesh, %s\n", MESH_X_TILES, MESH_Y_TILES, compute_unit);
#if NUM_HARTS > 1
#ifdef  CLUSTER
    if (is_master_core()) printf("WARNING | Multi-tile sharding of linalg_lu_solve not implemented yet: every tile solves the whole system on its own copy of the data (the work is still split across the %d cores of each tile cluster)\n", NUM_CORES);
#else   /* CLUSTER */
    if (is_master_core()) printf("WARNING | Multi-tile sharding of linalg_lu_solve not implemented yet: every tile solves the whole system on its own copy of the data\n");
#endif  /* CLUSTER */
#endif  /* NUM_HARTS */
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
    if (is_master_core()) printf("\n##################################### LINALG_LU_SOLVE TEST ####################################\n\n");
#endif  /* ENABLE_LOGGING */

    ret = test_linalg_lu_solve();

#ifdef  ENABLE_LOGGING
    if (is_master_core()) printf("\n##########################################################################################\n\n");
#endif  /* ENABLE_LOGGING */

    return ret;
}

int main()
{
    return test_kickoff();
}
