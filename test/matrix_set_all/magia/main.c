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
TILE_BSS int shard_row_start;
TILE_BSS int shard_rows;
TILE_BSS play_fmt_t set_val;

static void initialize_matrices()
{
    int rows;
    int left;
    int id;

    id = get_hartid();
    rows = DIM_M / NUM_HARTS;
    left = DIM_M % NUM_HARTS;
    shard_row_start = id * rows + (id < left ? id : left);
    shard_rows = rows + (id < left ? 1 : 0);

    shard_result = my_alloc(shard_rows * DIM_N * sizeof(play_fmt_t));

    for (int m = 0; m < shard_rows; m++) {
        for (int n = 0; n < DIM_N; n++)
            shard_result[m * DIM_N + n] = 0;
    }

    set_val = value;
}

static void store_result()
{
    idma_memcpy_1d(1, (uint32_t) (result + shard_row_start * DIM_N), (uint32_t) shard_result, shard_rows * DIM_N * sizeof(play_fmt_t));
    eu_idma_wait_o2a(WFE);
}

static void check_result()
{
    bool test_result;

    if (!is_master_core())
        return;

    test_result = matrix_compare(result, mat, DIM_M, DIM_N);

#ifdef  PRINT_DATA
    scalar_print(set_val, "value");
    matrix_print(result, DIM_M, DIM_N, "result");
    matrix_print(mat, DIM_M, DIM_N, "expected");
#endif  /* PRINT_DATA */

    printf("INFO | Test %s\n", test_result ? "SUCCESS" : "FAILED");
}

static void run_test()
{
    volatile int m;
    volatile int n;
    initialize_matrices();
    m = shard_rows;
    n = DIM_N;
    barrier();

    INIT_STATS();
    START_LOOP_STATS();
    START_STATS();
    matrix_set_all(shard_result, set_val, m, n);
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

static int test_matrix_set_all()
{
    int ret;

#ifdef  ENABLE_LOGGING
    if (is_master_core()) printf("INFO | Running 'matrix_set_all' test on MAGIA %dx%d mesh, %s\n", MESH_X_TILES, MESH_Y_TILES, compute_unit);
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
    if (is_master_core()) printf("\n##################################### MATRIX_SET_ALL TEST ####################################\n\n");
#endif  /* ENABLE_LOGGING */

    ret = test_matrix_set_all();

#ifdef  ENABLE_LOGGING
    if (is_master_core()) printf("\n##########################################################################################\n\n");
#endif  /* ENABLE_LOGGING */

    return ret;
}

int main()
{
    return test_kickoff();
}
