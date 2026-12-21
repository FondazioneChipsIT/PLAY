#include "tile.h"

#include "play.h"

#include "matrix_swap_rows_params.h"

static void matrix_swap_rows_magia_cluster(void *arg)
{
    volatile matrix_swap_rows_params_t *params;
    play_fmt_t * restrict mat_a;
    play_fmt_t * restrict mat_b;
    play_fmt_t * restrict mat;
    int core_has_leftovers;
    play_fmt_t tmp;
    int row_a;
    int row_b;
    int dim_N;
    int id;
    int i;

    params = arg;
    mat = params->mat;
    row_a = params->row_a;
    row_b = params->row_b;
    dim_N = params->dim_N;

    id = cl_core_id();
    core_has_leftovers = (dim_N % 2) & (id == (dim_N / 2) % NUM_CORES);
    mat_a = &mat[row_a * dim_N];
    mat_b = &mat[row_b * dim_N];

    UNROLL_VEC(2)
    for (i = 2 * id; (i + 1) < dim_N; i += 2 * NUM_CORES) {
        int idx1, idx2;
        play_fmt_t a1, a2;
        play_fmt_t b1, b2;

        idx1 = i;
        idx2 = i + 1;
        a1 = mat_a[idx1];
        b1 = mat_b[idx1];
        a2 = mat_a[idx2];
        b2 = mat_b[idx2];

        mat_a[idx1] = b1;
        mat_b[idx1] = a1;
        mat_a[idx2] = b2;
        mat_b[idx2] = a2;
    }

    if (core_has_leftovers) {
        tmp = mat_a[dim_N - 1];
        mat_a[dim_N - 1] = mat_b[dim_N - 1];
        mat_b[dim_N - 1] = tmp;
    }

#if NUM_CORES > 1
    cl_eu_team_barrier();
#endif
}

int matrix_swap_rows_magia_cluster_task(void *params)
{
    cl_eu_team_fork(NUM_CORES, matrix_swap_rows_magia_cluster, params);

    return 0;
}
