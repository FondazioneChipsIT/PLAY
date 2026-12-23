#include <stdbool.h>
#include <math.h>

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
#define SHARD_NOTE " (the work is still split across the " STR(NUM_CORES) " cores of each tile cluster)"
#else   /* CLUSTER */
static const char compute_unit[] = "Spatz";
#define SHARD_NOTE ""
#endif  /* CLUSTER */
#endif  /* ENABLE_LOGGING */

play_fmt_t result[DIM_M * DIM_N] __attribute__((aligned(4)));
play_fmt_t result_V[DIM_N * DIM_N] __attribute__((aligned(4)));
play_fmt_t result_S[DIM_N] __attribute__((aligned(4)));
TILE_BSS play_fmt_t *tile_src;
TILE_BSS play_fmt_t *tile_V;
TILE_BSS play_fmt_t *tile_S;
TILE_BSS play_fmt_t *tile_result;

static void sort_results_descending(play_fmt_t *result, play_fmt_t *mat_V, play_fmt_t *vec_S, const int dim_M, const int dim_N) {
    play_fmt_t tmp;
    int max_idx;

    if (!is_master_core())
        return;

    for (int idx = 0; idx < (dim_N - 1); idx++) {
        max_idx = idx;
        for (int n = (idx + 1); n < dim_N; n++) {
            if (fabs(vec_S[n]) > fabs(vec_S[max_idx]))
                max_idx = n;
        }

        if (max_idx != idx) {
            tmp = vec_S[max_idx];
            vec_S[max_idx] = vec_S[idx];
            vec_S[idx] = tmp;

            for (int m = 0; m < dim_M; m++) {
                tmp = result[m * dim_N + max_idx];
                result[m * dim_N + max_idx] = result[m * dim_N + idx];
                result[m * dim_N + idx] = tmp;
            }

            for (int n = 0; n < dim_N; n++) {
                tmp = mat_V[n * dim_N + max_idx];
                mat_V[n * dim_N + max_idx] = mat_V[n * dim_N + idx];
                mat_V[n * dim_N + idx] = tmp;
            }
        }
    }
}

static void allocate_data()
{
    tile_src = my_alloc(DIM_M * DIM_N * sizeof(play_fmt_t));
    tile_V = my_alloc(DIM_N * DIM_N * sizeof(play_fmt_t));
    tile_S = my_alloc(DIM_N * sizeof(play_fmt_t));
    tile_result = my_alloc(DIM_M * DIM_N * sizeof(play_fmt_t));
}

static void initialize_data()
{
    idma_memcpy_1d(0, (uint32_t) mat, (uint32_t) tile_src, DIM_M * DIM_N * sizeof(play_fmt_t));
    eu_idma_wait_a2o(WFE);

    for (int m = 0; m < DIM_M; m++) {
        for (int n = 0; n < DIM_N; n++)
            tile_result[m * DIM_N + n] = 0;
    }

    for (int m = 0; m < DIM_N; m++) {
        for (int n = 0; n < DIM_N; n++)
            tile_V[m * DIM_N + n] = 0;
    }

    for (int n = 0; n < DIM_N; n++)
        tile_S[n] = 0;
}

static void store_result()
{
    if (!is_master_core())
        return;

    idma_memcpy_1d(1, (uint32_t) result, (uint32_t) tile_result, DIM_M * DIM_N * sizeof(play_fmt_t));
    eu_idma_wait_o2a(WFE);
    idma_memcpy_1d(1, (uint32_t) result_V, (uint32_t) tile_V, DIM_N * DIM_N * sizeof(play_fmt_t));
    eu_idma_wait_o2a(WFE);
    idma_memcpy_1d(1, (uint32_t) result_S, (uint32_t) tile_S, DIM_N * sizeof(play_fmt_t));
    eu_idma_wait_o2a(WFE);
}

static void check_result()
{
    bool test_result;
    bool res_cmp;
    bool s_cmp;
    bool v_cmp;

    if (!is_master_core())
        return;

    res_cmp = matrix_compare_abs(result, expected, DIM_M, DIM_N);
    if (!res_cmp)
        printf("INFO | Result matrix is wrong\n");

    v_cmp = matrix_compare_abs(result_V, V, DIM_N, DIM_N);
    if (!v_cmp)
        printf("INFO | V matrix is wrong\n");

    s_cmp = vector_compare_abs(result_S, S, DIM_N);
    if (!s_cmp)
        printf("INFO | S vector is wrong\n");

    test_result = res_cmp && v_cmp && s_cmp;

#ifdef  PRINT_DATA
    matrix_print(mat, DIM_M, DIM_N, "mat");
    matrix_print(result_V, DIM_N, DIM_N, "computed V");
    matrix_print(V, DIM_N, DIM_N, "expected V");
    vector_print(result_S, DIM_N, "computed S");
    vector_print(S, DIM_N, "expected S");
    matrix_print(result, DIM_M, DIM_N, "result");
    matrix_print(expected, DIM_M, DIM_N, "expected");
#endif  /* PRINT_DATA */

    printf("INFO | Test %s\n", test_result ? "SUCCESS" : "FAILED");
}

static void run_test()
{
    volatile int m;
    volatile int n;
    allocate_data();
    m = DIM_M;
    n = DIM_N;

    INIT_STATS();
    START_LOOP_STATS();
    initialize_data();
    barrier();
    START_STATS();
    linalg_svd(tile_src, tile_result, tile_V, tile_S, m, n);
    STOP_STATS();
    END_LOOP_STATS();

    store_result();
    barrier();
    sort_results_descending(result, result_V, result_S, DIM_M, DIM_N);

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

static int test_linalg_svd()
{
    int ret;

#ifdef  ENABLE_LOGGING
    if (is_master_core()) printf("INFO | Running 'linalg_svd' test on MAGIA %dx%d mesh, %s\n", MESH_X_TILES, MESH_Y_TILES, compute_unit);
#if NUM_HARTS > 1
    if (is_master_core()) printf("WARNING | Multi-tile sharding of linalg_svd not implemented yet: every tile runs the whole decomposition on its own copy of the matrix" SHARD_NOTE "\n");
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
    if (is_master_core()) printf("\n##################################### LINALG_SVD TEST ####################################\n\n");
#endif  /* ENABLE_LOGGING */

    ret = test_linalg_svd();

#ifdef  ENABLE_LOGGING
    if (is_master_core()) printf("\n##########################################################################################\n\n");
#endif  /* ENABLE_LOGGING */

    return ret;
}

int main()
{
    return test_kickoff();
}
