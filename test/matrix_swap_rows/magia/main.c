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

play_fmt_t result[DIM_M * DIM_N] __attribute__((aligned(4)));
TILE_BSS play_fmt_t *shard_result;
TILE_BSS int shard_col_start;
TILE_BSS int shard_cols;
TILE_BSS int row_a;
TILE_BSS int row_b;

static void allocate_matrices()
{
    int cols;
    int left;
    int id;

    id = get_hartid();
    cols = DIM_N / NUM_HARTS;
    left = DIM_N % NUM_HARTS;
    shard_col_start = id * cols + (id < left ? id : left);
    shard_cols = cols + (id < left ? 1 : 0);

    shard_result = my_alloc(DIM_M * shard_cols * sizeof(play_fmt_t));
}

static void initialize_matrices()
{
    idma_memcpy_2d(0, (uint32_t) (mat + shard_col_start), (uint32_t) shard_result, shard_cols * sizeof(play_fmt_t), DIM_N * sizeof(play_fmt_t), DIM_M);
    eu_idma_wait_a2o(WFE);

    row_a = rowA;
    row_b = rowB;
}

static void store_result()
{
    idma_memcpy_2d(1, (uint32_t) (result + shard_col_start), (uint32_t) shard_result, shard_cols * sizeof(play_fmt_t), DIM_N * sizeof(play_fmt_t), DIM_M);
    eu_idma_wait_o2a(WFE);
}

static void check_result()
{
    bool test_result;

    if (!is_master_core())
        return;

    test_result = matrix_compare(result, expected, DIM_M, DIM_N);

#ifdef  PRINT_DATA
    scalar_print(row_a, "row_a");
    scalar_print(row_b, "row_b");
    matrix_print(mat, DIM_M, DIM_N, "src");
    matrix_print(result, DIM_M, DIM_N, "result");
    matrix_print(expected, DIM_M, DIM_N, "expected");
#endif  /* PRINT_DATA */

    printf("INFO | Test %s\n", test_result ? "SUCCESS" : "FAILED");
}

static void run_test()
{
    volatile int n;
    allocate_matrices();
    n = shard_cols;

    INIT_STATS();
    START_LOOP_STATS();
    initialize_matrices();
    barrier();
    START_STATS();
    matrix_swap_rows(shard_result, row_a, row_b, n);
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

static int test_matrix_swap_rows()
{
    int ret;

#ifdef  ENABLE_LOGGING
    if (is_master_core()) printf("INFO | Running 'matrix_swap_rows' test on MAGIA %dx%d mesh, %s\n", MESH_X_TILES, MESH_Y_TILES, compute_unit);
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
    if (is_master_core()) printf("\n##################################### MATRIX_SWAP_ROWS TEST ####################################\n\n");
#endif  /* ENABLE_LOGGING */

    ret = test_matrix_swap_rows();

#ifdef  ENABLE_LOGGING
    if (is_master_core()) printf("\n##########################################################################################\n\n");
#endif  /* ENABLE_LOGGING */

    return ret;
}

int main()
{
    return test_kickoff();
}
