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

play_fmt_t result[DIM_M * DIM_M] __attribute__((aligned(4)));
play_fmt_t result_V[DIM_M * DIM_M] __attribute__((aligned(4)));
play_fmt_t result_S[DIM_M] __attribute__((aligned(4)));
TILE_BSS play_fmt_t *tile_src;
TILE_BSS play_fmt_t *tile_V;
TILE_BSS play_fmt_t *tile_S;

static void sort_results_descending(play_fmt_t *result, play_fmt_t *mat_V, play_fmt_t *vec_S, const int dim_M) {
    play_fmt_t tmp;
    int max_idx;

    if (!is_master_core())
        return;

    for (int i = 0; i < (dim_M - 1); i++) {
        max_idx = i;
        for (int j = (i + 1); j < dim_M; j++) {
            if (fabs(vec_S[j]) > fabs(vec_S[max_idx])) {
                max_idx = j;
            }
        }

        if (max_idx != i) {
            tmp = vec_S[i];
            vec_S[i] = vec_S[max_idx];
            vec_S[max_idx] = tmp;

            tmp = result[i * dim_M + i];
            result[i * dim_M + i] = result[max_idx * dim_M + max_idx];
            result[max_idx * dim_M + max_idx] = tmp;

            for (int k = 0; k < dim_M; k++) {
                tmp = mat_V[k * dim_M + i];
                mat_V[k * dim_M + i] = mat_V[k * dim_M + max_idx];
                mat_V[k * dim_M + max_idx] = tmp;
            }
        }
    }
}

static void allocate_data()
{
    tile_src = my_alloc(DIM_M * DIM_M * sizeof(play_fmt_t));
    tile_V = my_alloc(DIM_M * DIM_M * sizeof(play_fmt_t));
    tile_S = my_alloc(DIM_M * sizeof(play_fmt_t));
}

static void initialize_data()
{
    idma_memcpy_1d(0, (uint32_t) mat, (uint32_t) tile_src, DIM_M * DIM_M * sizeof(play_fmt_t));
    eu_idma_wait_a2o(WFE);

    for (int m = 0; m < DIM_M; m++) {
        for (int n = 0; n < DIM_M; n++)
            tile_V[m * DIM_M + n] = 0;
    }

    for (int m = 0; m < DIM_M; m++)
        tile_S[m] = 0;
}

static void store_result()
{
    if (!is_master_core())
        return;

    idma_memcpy_1d(1, (uint32_t) result, (uint32_t) tile_src, DIM_M * DIM_M * sizeof(play_fmt_t));
    eu_idma_wait_o2a(WFE);
    idma_memcpy_1d(1, (uint32_t) result_V, (uint32_t) tile_V, DIM_M * DIM_M * sizeof(play_fmt_t));
    eu_idma_wait_o2a(WFE);
    idma_memcpy_1d(1, (uint32_t) result_S, (uint32_t) tile_S, DIM_M * sizeof(play_fmt_t));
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

    res_cmp = matrix_compare_abs(result, expected, DIM_M, DIM_M);
    if (!res_cmp)
        printf("INFO | Result matrix is wrong\n");

    v_cmp = matrix_compare_abs(result_V, V, DIM_M, DIM_M);
    if (!v_cmp)
        printf("INFO | V matrix is wrong\n");

    s_cmp = vector_compare_abs(result_S, S, DIM_M);
    if (!s_cmp)
        printf("INFO | S vector is wrong\n");

    test_result = res_cmp && v_cmp && s_cmp;

#ifdef  PRINT_DATA
    matrix_print(result_V, DIM_M, DIM_M, "computed V");
    matrix_print(V, DIM_M, DIM_M, "expected V");
    vector_print(result_S, DIM_M, "computed S");
    vector_print(S, DIM_M, "expected S");
    matrix_print(result, DIM_M, DIM_M, "result");
    matrix_print(expected, DIM_M, DIM_M, "expected");
#endif  /* PRINT_DATA */

    printf("INFO | Test %s\n", test_result ? "SUCCESS" : "FAILED");
}

static void run_test()
{
    volatile int m;
    allocate_data();
    m = DIM_M;

    INIT_STATS();
    START_LOOP_STATS();
    initialize_data();
    barrier();
    START_STATS();
    linalg_svd_jacobi(tile_src, tile_V, tile_S, m);
    STOP_STATS();
    END_LOOP_STATS();

    store_result();
    barrier();
    sort_results_descending(result, result_V, result_S, DIM_M);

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

static int test_linalg_svd_jacobi()
{
    int ret;

#ifdef  ENABLE_LOGGING
    if (is_master_core()) printf("INFO | Running 'linalg_svd_jacobi' test on MAGIA %dx%d mesh, %s\n", MESH_X_TILES, MESH_Y_TILES, compute_unit);
#if NUM_HARTS > 1
    if (is_master_core()) printf("WARNING | Multi-tile sharding of linalg_svd_jacobi not implemented yet: every tile runs the whole diagonalization on its own copy of the matrix" SHARD_NOTE "\n");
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
    if (is_master_core()) printf("\n##################################### LINALG_SVD_JACOBI TEST ####################################\n\n");
#endif  /* ENABLE_LOGGING */

    ret = test_linalg_svd_jacobi();

#ifdef  ENABLE_LOGGING
    if (is_master_core()) printf("\n##########################################################################################\n\n");
#endif  /* ENABLE_LOGGING */

    return ret;
}

int main()
{
    return test_kickoff();
}
