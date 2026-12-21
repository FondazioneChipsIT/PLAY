#include "internal/arch_interface.h"
#include "play.h"

#include "pmsis.h"

#ifdef  CLUSTER

#ifdef PLAY_PACKED

static int matrix_set_all_pulp_open_cluster(play_fmt_t * restrict mat, const play_fmt_t val, const int dim_M, const int dim_N)
{
    play_fmt_packed_t * restrict mat_packed;
    play_fmt_packed_t val_packed;
    int core_has_leftovers;
    int num_pairs;
    int len;
    int id;
    int i;

    id = pi_core_id();
    len = dim_M * dim_N;
    num_pairs = len / 2;
    core_has_leftovers = (len % 4) & (id == (len / 4) % NUM_CORES);
    mat_packed = (play_fmt_packed_t *) mat;
    val_packed[0] = val;
    val_packed[1] = val;

    /* CV32E40P hardware loops need at least three instructions: unrolled by 2, the two packed stores
     * become four and need no nop. gcc 7 ignores the pragma, so the gcc code is unchanged. */
    UNROLL(2)
    for (i = 2 * id; (i + 1) < num_pairs; i += 2 * NUM_CORES) {
        int idx1, idx2;

        idx1 = i;
        idx2 = i + 1;
        mat_packed[idx1] = val_packed;
        mat_packed[idx2] = val_packed;
    }

    if (core_has_leftovers)
        for (i = len - (len % 4); i < len; i++)
            mat[i] = val;

#if NUM_CORES > 1
    pi_cl_team_barrier();
#endif

    return 0;
}

#else   /* PLAY_PACKED */

static int matrix_set_all_pulp_open_cluster(play_fmt_t * restrict mat, const play_fmt_t val, const int dim_M, const int dim_N)
{
    int core_has_leftovers;
    int len;
    int id;
    int i;

    id = pi_core_id();
    len = dim_M * dim_N;
    core_has_leftovers = (len % 2) & (id == (len / 2) % NUM_CORES);

    UNROLL(2)
    for (i = 2 * id; (i + 1) < len; i += 2 * NUM_CORES) {
        int idx1, idx2;

        idx1 = i;
        idx2 = i + 1;
        mat[idx1] = val;
        mat[idx2] = val;
    }

    if (core_has_leftovers)
        mat[len - 1] = val;

#if NUM_CORES > 1
    pi_cl_team_barrier();
#endif

    return 0;
}

#endif  /* PLAY_PACKED */

#else   /* CLUSTER */

static int matrix_set_all_pulp_open_fc(play_fmt_t * restrict mat, const play_fmt_t val, const int dim_M, const int dim_N)
{
    for (int m = 0; m < dim_M; m++)
        for (int n = 0; n < dim_N; n++)
            mat[m * dim_N + n] = val;

    return 0;
}

#endif  /* CLUSTER */

int matrix_set_all_impl(play_fmt_t * restrict mat, const play_fmt_t val, const int dim_M, const int dim_N)
{
    int ret;

#ifdef CLUSTER
    ret = matrix_set_all_pulp_open_cluster(mat, val, dim_M, dim_N);
#else
    ret = matrix_set_all_pulp_open_fc(mat, val, dim_M, dim_N);
#endif

    return ret;
}
