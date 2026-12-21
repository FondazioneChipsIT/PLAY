#include "internal/arch_interface.h"
#include "play.h"

#include "pmsis.h"

#ifdef  CLUSTER

#ifdef PLAY_PACKED

static int matrix_memcpy_pulp_open_cluster(const play_fmt_t * restrict src, play_fmt_t * restrict dst, const int dim_M, const int dim_N)
{
    const play_fmt_packed_t * restrict src_packed;
    play_fmt_packed_t * restrict dst_packed;
    int core_has_leftovers;
    int num_pairs;
    int len;
    int id;
    int i;

    id = pi_core_id();
    len = dim_M * dim_N;
    num_pairs = len / 2;
    core_has_leftovers = (len % 4) & (id == (len / 4) % NUM_CORES);
    src_packed = (const play_fmt_packed_t *) src;
    dst_packed = (play_fmt_packed_t *) dst;

    for (i = 2 * id; (i + 1) < num_pairs; i += 2 * NUM_CORES) {
        int idx1, idx2;
        play_fmt_packed_t src1, src2;

        idx1 = i;
        idx2 = i + 1;
        src1 = src_packed[idx1];
        src2 = src_packed[idx2];

        dst_packed[idx1] = src1;
        dst_packed[idx2] = src2;
    }

    if (core_has_leftovers)
        for (i = len - (len % 4); i < len; i++)
            dst[i] = src[i];

#if NUM_CORES > 1
    pi_cl_team_barrier();
#endif

    return 0;
}

#else   /* PLAY_PACKED */

static int matrix_memcpy_pulp_open_cluster(const play_fmt_t * restrict src, play_fmt_t * restrict dst, const int dim_M, const int dim_N)
{
    int core_has_leftovers;
    int len;
    int id;
    int i;

    id = pi_core_id();
    len = dim_M * dim_N;
    core_has_leftovers = (len % 2) & (id == (len / 2) % NUM_CORES);

    UNROLL_VEC(2)
    for (i = 2 * id; (i + 1) < len; i += 2 * NUM_CORES) {
        int idx1, idx2;
        play_fmt_t src1, src2;

        idx1 = i;
        idx2 = i + 1;
        src1 = src[idx1];
        src2 = src[idx2];

        dst[idx1] = src1;
        dst[idx2] = src2;
    }

    if (core_has_leftovers)
        dst[len - 1] = src[len - 1];

#if NUM_CORES > 1
    pi_cl_team_barrier();
#endif

    return 0;
}

#endif  /* PLAY_PACKED */

#else   /* CLUSTER */

static int matrix_memcpy_pulp_open_fc(const play_fmt_t * restrict src, play_fmt_t * restrict dst, const int dim_M, const int dim_N)
{
    for (int m = 0; m < dim_M; m++)
        for (int n = 0; n < dim_N; n++)
            dst[m * dim_N + n] = src[m * dim_N + n];

    return 0;
}

#endif  /* CLUSTER */

int matrix_memcpy_impl(const play_fmt_t * restrict src, play_fmt_t * restrict dst, const int dim_M, const int dim_N)
{
    int ret;

#ifdef  CLUSTER
    ret = matrix_memcpy_pulp_open_cluster(src, dst, dim_M, dim_N);
#else   /* CLUSTER */
    ret = matrix_memcpy_pulp_open_fc(src, dst, dim_M, dim_N);
#endif  /* CLUSTER */

    return ret;
}
