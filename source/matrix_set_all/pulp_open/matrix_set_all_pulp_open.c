#include "internal/arch_interface.h"
#include "play.h"

#include "pmsis.h"

#ifdef  CLUSTER

#ifdef PLAY_PACKED

static int matrix_set_all_pulp_open_cluster(play_fmt_t * restrict mat, const play_fmt_t val, const int dim_M, const int dim_N)
{
    play_fmt_packed_t *m2;
    play_fmt_packed_t val2;
    int row_start;
    int row_end;
    int block;
    int left;
    int pairs;
    int id;
    int i, j;

    id = pi_core_id();
    block = dim_M / NUM_CORES;
    left = dim_M % NUM_CORES;
    row_start = id * block + (id < left ? id : left);
    row_end = row_start + block + (id < left ? 1 : 0);

    val2[0] = val;
    val2[1] = val;

    i = row_start * dim_N;
    if ((i & 1) && (i < row_end * dim_N)) {
        mat[i] = val;
        i++;
    }

    m2 = (play_fmt_packed_t *) &mat[i];
    pairs = (row_end * dim_N - i) / 2;

    /* CV32E40P hardware loops need at least three instructions: unrolled by 2, the two packed stores
     * become four and need no nop. gcc 7 ignores the pragma, so the gcc code is unchanged. */
    UNROLL(2)
    for (j = 0; (j + 1) < pairs; j += 2) {
        m2[j] = val2;
        m2[j + 1] = val2;
    }
    if (j < pairs)
        m2[j] = val2;

    i += 2 * pairs;
    if (i < row_end * dim_N)
        mat[i] = val;

#if NUM_CORES > 1
    pi_cl_team_barrier();
#endif

    return 0;
}

#else   /* PLAY_PACKED */

static int matrix_set_all_pulp_open_cluster(play_fmt_t * restrict mat, const play_fmt_t val, const int dim_M, const int dim_N)
{
    int len;
    int id;
    int i;

    id = pi_core_id();
    len = dim_M * dim_N;

    UNROLL_VEC(2)
    for (i = 2 * id; (i + 1) < len; i += 2 * NUM_CORES) {
        int idx1, idx2;

        idx1 = i;
        idx2 = i + 1;

        mat[idx1] = val;
        mat[idx2] = val;
    }

    if ((len % 2) && (id == (len / 2) % NUM_CORES))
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
