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

play_fmt_t result[DIM_N * DIM_P] __attribute__((aligned(4)));
TILE_BSS play_fmt_t *shard_src_a;
TILE_BSS play_fmt_t *shard_src_b;
TILE_BSS play_fmt_t *shard_result;
TILE_BSS int shard_row_start;
TILE_BSS int shard_rows;

static void initialize_matrices()
{
    int rows;
    int left;
    int id;

    id = get_hartid();
    rows = DIM_N / NUM_HARTS;
    left = DIM_N % NUM_HARTS;
    shard_row_start = id * rows + (id < left ? id : left);
    shard_rows = rows + (id < left ? 1 : 0);

    shard_src_a = my_alloc(DIM_M * shard_rows * sizeof(play_fmt_t));
    shard_src_b = my_alloc(DIM_M * DIM_P * sizeof(play_fmt_t));
    shard_result = my_alloc(shard_rows * DIM_P * sizeof(play_fmt_t));

    idma_memcpy_2d(0, (uint32_t) (mat_a + shard_row_start), (uint32_t) shard_src_a, shard_rows * sizeof(play_fmt_t), DIM_N * sizeof(play_fmt_t), DIM_M);
    eu_idma_wait_a2o(WFE);
    idma_memcpy_1d(0, (uint32_t) mat_b, (uint32_t) shard_src_b, DIM_M * DIM_P * sizeof(play_fmt_t));
    eu_idma_wait_a2o(WFE);

    for (int n = 0; n < shard_rows; n++) {
        for (int p = 0; p < DIM_P; p++) {
            shard_result[n * DIM_P + p] = 0;
        }
    }
}

static void store_result()
{
    idma_memcpy_1d(1, (uint32_t) (result + shard_row_start * DIM_P), (uint32_t) shard_result, shard_rows * DIM_P * sizeof(play_fmt_t));
    eu_idma_wait_o2a(WFE);
}

static void check_result()
{
    bool test_result;

    if (!is_master_core())
        return;

    test_result = matrix_compare(result, expected, DIM_N, DIM_P);

#ifdef  PRINT_DATA
    matrix_print(mat_a, DIM_M, DIM_N, "src_a");
    matrix_print(mat_b, DIM_M, DIM_P, "src_b");
    matrix_print(result, DIM_N, DIM_P, "result");
    matrix_print(expected, DIM_N, DIM_P, "expected");
#endif  /* PRINT_DATA */

    printf("INFO | Test %s\n", test_result ? "SUCCESS" : "FAILED");
}

static void run_test()
{
    volatile int m;
    volatile int n;
    volatile int p;
    initialize_matrices();
    m = DIM_M;
    n = shard_rows;
    p = DIM_P;
    barrier();

    INIT_STATS();
    START_LOOP_STATS();
    START_STATS();
    matrix_mul_trans_A(shard_src_a, shard_src_b, shard_result, m, n, p);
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

static int test_matrix_mul_trans_A()
{
    int ret;

#ifdef  ENABLE_LOGGING
    if (is_master_core()) printf("INFO | Running 'matrix_mul_trans_A' test on MAGIA %dx%d mesh, %s\n", MESH_X_TILES, MESH_Y_TILES, compute_unit);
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
    if (is_master_core()) printf("\n##################################### MATRIX_MUL_TRANS_A TEST ####################################\n\n");
#endif  /* ENABLE_LOGGING */

    ret = test_matrix_mul_trans_A();

#ifdef  ENABLE_LOGGING
    if (is_master_core()) printf("\n##########################################################################################\n\n");
#endif  /* ENABLE_LOGGING */

    return ret;
}

int main()
{
    return test_kickoff();
}
