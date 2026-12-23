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

play_fmt_t result[DIM_N * DIM_M] __attribute__((aligned(4)));
TILE_BSS play_fmt_t *shard_src;
TILE_BSS play_fmt_t *shard_result;
TILE_BSS int shard_row_start;
TILE_BSS int shard_rows;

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

    shard_src = my_alloc(shard_rows * DIM_N * sizeof(play_fmt_t));
    shard_result = my_alloc(DIM_N * shard_rows * sizeof(play_fmt_t));

    idma_memcpy_1d(0, (uint32_t) (mat + shard_row_start * DIM_N), (uint32_t) shard_src, shard_rows * DIM_N * sizeof(play_fmt_t));
    eu_idma_wait_a2o(WFE);

    for (int n = 0; n < DIM_N; n++) {
        for (int m = 0; m < shard_rows; m++) {
            shard_result[n * shard_rows + m] = 0;
        }
    }
}

static void store_result()
{
    idma_memcpy_2d(1, (uint32_t) (result + shard_row_start), (uint32_t) shard_result, shard_rows * sizeof(play_fmt_t), DIM_M * sizeof(play_fmt_t), DIM_N);
    eu_idma_wait_o2a(WFE);
}

static void check_result()
{
    bool test_result;

    if (!is_master_core())
        return;

    test_result = matrix_compare(result, expected, DIM_N, DIM_M);

#ifdef  PRINT_DATA
    matrix_print(mat, DIM_M, DIM_N, "src");
    matrix_print(result, DIM_N, DIM_M, "result");
    matrix_print(expected, DIM_N, DIM_M, "expected");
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
    matrix_trans(shard_src, shard_result, m, n);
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

static int test_matrix_trans()
{
    int ret;

#ifdef  ENABLE_LOGGING
    if (is_master_core()) printf("INFO | Running 'matrix_trans' test on MAGIA %dx%d mesh, %s\n", MESH_X_TILES, MESH_Y_TILES, compute_unit);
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
    if (is_master_core()) printf("\n##################################### MATRIX_TRANS TEST ####################################\n\n");
#endif  /* ENABLE_LOGGING */

    ret = test_matrix_trans();

#ifdef  ENABLE_LOGGING
    if (is_master_core()) printf("\n##########################################################################################\n\n");
#endif  /* ENABLE_LOGGING */

    return ret;
}

int main()
{
    return test_kickoff();
}
