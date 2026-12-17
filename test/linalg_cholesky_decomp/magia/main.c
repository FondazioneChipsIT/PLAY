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

float result[DIM_M * DIM_M] __attribute__((aligned(4)));
TILE_BSS float *tile_src;
TILE_BSS float *tile_result;

static void initialize_matrices()
{
    tile_src = my_alloc(DIM_M * DIM_M * sizeof(float));
    tile_result = my_alloc(DIM_M * DIM_M * sizeof(float));

    idma_memcpy_1d(0, (uint32_t) mat, (uint32_t) tile_src, DIM_M * DIM_M * sizeof(float));
    eu_idma_wait_a2o(WFE);

    for (int m = 0; m < DIM_M; m++) {
        for (int n = 0; n < DIM_M; n++) {
            tile_result[m * DIM_M + n] = 0;
        }
    }
}

static void store_result()
{
    if (!is_master_core())
        return;

    idma_memcpy_1d(1, (uint32_t) result, (uint32_t) tile_result, DIM_M * DIM_M * sizeof(float));
    eu_idma_wait_o2a(WFE);
}

static void check_result()
{
    bool test_result;

    if (!is_master_core())
        return;

    test_result = matrix_compare(result, expected, DIM_M, DIM_M);

#ifdef  PRINT_DATA
    matrix_print(mat, DIM_M, DIM_M, "mat");
    matrix_print(result, DIM_M, DIM_M, "result");
    matrix_print(expected, DIM_M, DIM_M, "expected");
#endif  /* PRINT_DATA */

    printf("INFO | Test %s\n", test_result ? "SUCCESS" : "FAILED");
}

static void run_test()
{
    volatile int m;
    initialize_matrices();
    m = DIM_M;
    barrier();

    INIT_STATS();
    START_LOOP_STATS();
    START_STATS();
    linalg_cholesky_decomp(tile_src, tile_result, m);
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

static int test_linalg_cholesky_decomp()
{
    int ret;

#ifdef  ENABLE_LOGGING
    if (is_master_core()) printf("INFO | Running 'linalg_cholesky_decomp' test on MAGIA %dx%d mesh, %s\n", MESH_X_TILES, MESH_Y_TILES, compute_unit);
#if NUM_HARTS > 1
#ifdef  CLUSTER
    if (is_master_core()) printf("WARNING | Multi-tile sharding of linalg_cholesky_decomp not implemented yet: every tile runs the whole decomposition on its own copy of the matrix (the work is still split across the %d cores of each tile cluster)\n", NUM_CORES);
#else   /* CLUSTER */
    if (is_master_core()) printf("WARNING | Multi-tile sharding of linalg_cholesky_decomp not implemented yet: every tile runs the whole decomposition on its own copy of the matrix\n");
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
    if (is_master_core()) printf("\n##################################### LINALG_CHOLESKY_DECOMP TEST ####################################\n\n");
#endif  /* ENABLE_LOGGING */

    ret = test_linalg_cholesky_decomp();

#ifdef  ENABLE_LOGGING
    if (is_master_core()) printf("\n##########################################################################################\n\n");
#endif  /* ENABLE_LOGGING */

    return ret;
}

int main()
{
    return test_kickoff();
}
