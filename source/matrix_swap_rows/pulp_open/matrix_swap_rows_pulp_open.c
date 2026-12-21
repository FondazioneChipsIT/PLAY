#include "internal/arch_interface.h"
#include "play.h"

#include "pmsis.h"

#ifdef CLUSTER

#ifdef PLAY_PACKED

static int matrix_swap_rows_pulp_open_cluster(play_fmt_t * restrict mat, const int row_a, const int row_b, const int dim_N)
{
    play_fmt_packed_t * restrict mat_a_packed;
    play_fmt_packed_t * restrict mat_b_packed;
    play_fmt_t * restrict mat_a;
    play_fmt_t * restrict mat_b;
    int core_has_leftovers;
    play_fmt_t tmp;
    int num_pairs;
    int id;
    int i;

    id = pi_core_id();
    num_pairs = dim_N / 2;
    core_has_leftovers = (dim_N % 4) & (id == (dim_N / 4) % NUM_CORES);
    mat_a = &mat[row_a * dim_N];
    mat_b = &mat[row_b * dim_N];
    mat_a_packed = (play_fmt_packed_t *) mat_a;
    mat_b_packed = (play_fmt_packed_t *) mat_b;

    for (i = 2 * id; (i + 1) < num_pairs; i += 2 * NUM_CORES) {
        int idx1, idx2;
        play_fmt_packed_t a1, a2;
        play_fmt_packed_t b1, b2;

        idx1 = i;
        idx2 = i + 1;
        a1 = mat_a_packed[idx1];
        b1 = mat_b_packed[idx1];
        a2 = mat_a_packed[idx2];
        b2 = mat_b_packed[idx2];

        mat_a_packed[idx1] = b1;
        mat_b_packed[idx1] = a1;
        mat_a_packed[idx2] = b2;
        mat_b_packed[idx2] = a2;
    }

    if (core_has_leftovers) {
        for (i = dim_N - (dim_N % 4); i < dim_N; i++) {
            tmp = mat_a[i];
            mat_a[i] = mat_b[i];
            mat_b[i] = tmp;
        }
    }

#if NUM_CORES > 1
    pi_cl_team_barrier();
#endif

    return 0;
}

#else   /* PLAY_PACKED */

static int matrix_swap_rows_pulp_open_cluster(play_fmt_t * restrict mat, const int row_a, const int row_b, const int dim_N)
{
    play_fmt_t * restrict mat_a;
    play_fmt_t * restrict mat_b;
    int core_has_leftovers;
    play_fmt_t tmp;
    int id;
    int i;

    id = pi_core_id();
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
    pi_cl_team_barrier();
#endif

    return 0;
}

#endif  /* PLAY_PACKED */

#else   /* CLUSTER */

static int matrix_swap_rows_pulp_open_fc(play_fmt_t * restrict mat, const int row_a, const int row_b, const int dim_N)
{
    play_fmt_t tmp;

    for (int n = 0; n < dim_N; n++) {
        tmp = mat[row_a * dim_N + n];
        mat[row_a * dim_N + n] = mat[row_b * dim_N + n];
        mat[row_b * dim_N + n] = tmp;
    }

    return 0;
}

#endif  /* CLUSTER */

int matrix_swap_rows_impl(play_fmt_t * restrict mat, const int row_a, const int row_b, const int dim_N)
{
    int ret;

#ifdef CLUSTER
    ret = matrix_swap_rows_pulp_open_cluster(mat, row_a, row_b, dim_N);
#else
    ret = matrix_swap_rows_pulp_open_fc(mat, row_a, row_b, dim_N);
#endif

    return ret;
}
