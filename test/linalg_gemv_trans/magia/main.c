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

play_fmt_t result[DIM_N] __attribute__((aligned(4)));
TILE_BSS play_fmt_t beta;
TILE_BSS play_fmt_t alpha;
TILE_BSS play_fmt_t *shard_mat;
TILE_BSS play_fmt_t *vec_x;
TILE_BSS play_fmt_t *shard_vec_y;
TILE_BSS play_fmt_t *shard_result;
TILE_BSS int shard_col_start;
TILE_BSS int shard_cols;

static void initialize_matrices()
{
    int cols;
    int left;
    int id;

    id = get_hartid();
    cols = DIM_N / NUM_HARTS;
    left = DIM_N % NUM_HARTS;
    shard_col_start = id * cols + (id < left ? id : left);
    shard_cols = cols + (id < left ? 1 : 0);

    shard_mat = my_alloc(DIM_M * shard_cols * sizeof(play_fmt_t));
    vec_x = my_alloc(DIM_M * sizeof(play_fmt_t));
    shard_vec_y = my_alloc(shard_cols * sizeof(play_fmt_t));
    shard_result = my_alloc(shard_cols * sizeof(play_fmt_t));

    idma_memcpy_2d(0, (uint32_t) (matA + shard_col_start), (uint32_t) shard_mat, shard_cols * sizeof(play_fmt_t), DIM_N * sizeof(play_fmt_t), DIM_M);
    eu_idma_wait_a2o(WFE);
    idma_memcpy_1d(0, (uint32_t) vecX, (uint32_t) vec_x, DIM_M * sizeof(play_fmt_t));
    eu_idma_wait_a2o(WFE);
    idma_memcpy_1d(0, (uint32_t) (vecY + shard_col_start), (uint32_t) shard_vec_y, shard_cols * sizeof(play_fmt_t));
    eu_idma_wait_a2o(WFE);

    for (int n = 0; n < shard_cols; n++)
        shard_result[n] = 0;

    alpha = a;
    beta = b;
}

static void store_result()
{
    idma_memcpy_1d(1, (uint32_t) (result + shard_col_start), (uint32_t) shard_result, shard_cols * sizeof(play_fmt_t));
    eu_idma_wait_o2a(WFE);
}

static void check_result()
{
    bool test_result;

    if (!is_master_core())
        return;

    test_result = vector_compare(result, expected, DIM_N);

#ifdef  PRINT_DATA
    scalar_print(alpha, "alpha");
    scalar_print(beta, "beta");
    vector_print(vecX, DIM_M, "vec_x");
    vector_print(vecY, DIM_N, "vec_y");
    matrix_print(matA, DIM_M, DIM_N, "mat");
    vector_print(result, DIM_N, "result");
    vector_print(expected, DIM_N, "expected");
#endif  /* PRINT_DATA */

    printf("INFO | Test %s\n", test_result ? "SUCCESS" : "FAILED");
}

static void run_test()
{
    volatile int m;
    volatile int n;
    initialize_matrices();
    m = DIM_M;
    n = shard_cols;
    barrier();

    INIT_STATS();
    START_LOOP_STATS();
    START_STATS();
    linalg_gemv_trans(shard_mat, vec_x, shard_vec_y, alpha, beta, shard_result, m, n);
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

static int test_linalg_gemv_trans()
{
    int ret;

#ifdef  ENABLE_LOGGING
    if (is_master_core()) printf("INFO | Running 'linalg_gemv_trans' test on MAGIA %dx%d mesh, %s\n", MESH_X_TILES, MESH_Y_TILES, compute_unit);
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
    if (is_master_core()) printf("\n##################################### LINALG_GEMV_TRANS TEST ####################################\n\n");
#endif  /* ENABLE_LOGGING */

    ret = test_linalg_gemv_trans();

#ifdef  ENABLE_LOGGING
    if (is_master_core()) printf("\n##########################################################################################\n\n");
#endif  /* ENABLE_LOGGING */

    return ret;
}

int main()
{
    return test_kickoff();
}
