#include "internal/arch_interface.h"
#include "play.h"

#include "pmsis.h"

#ifdef CLUSTER

PI_L1 play_fmt_t local_min[NUM_CORES];

#ifdef PLAY_PACKED

static int vector_min_pulp_open_cluster(const play_fmt_t * restrict src, play_fmt_t * restrict min, const int len)
{
    const play_fmt_packed_t * restrict src_packed;
    play_fmt_packed_t min_tmp1_packed;
    play_fmt_packed_t min_tmp2_packed;
    int core_has_leftovers;
    play_fmt_t min_tmp1;
    play_fmt_t min_tmp2;
    int num_pairs;
    int id;
    int i;

    id = pi_core_id();
    src_packed = (const play_fmt_packed_t *) src;
    num_pairs = len / 2;
    core_has_leftovers = (len % 4) & (id == (len / 4) % NUM_CORES);
    min_tmp1_packed[0] = src[0];
    min_tmp1_packed[1] = src[0];
    min_tmp2_packed = min_tmp1_packed;

    for (i = 2 * id; (i + 1) < num_pairs; i += 2 * NUM_CORES) {
        int idx1, idx2;
        play_fmt_packed_t src1, src2;

        idx1 = i;
        idx2 = i + 1;
        src1 = src_packed[idx1];
        src2 = src_packed[idx2];

        min_tmp1_packed = __FMIN2(src1, min_tmp1_packed);
        min_tmp2_packed = __FMIN2(src2, min_tmp2_packed);
    }

    min_tmp1_packed = __FMIN2(min_tmp1_packed, min_tmp2_packed);
    min_tmp1 = min_tmp1_packed[0];
    min_tmp2 = min_tmp1_packed[1];

    if (core_has_leftovers)
        for (i = len - (len % 4); i < len; i++)
            min_tmp1 = src[i] < min_tmp1 ? src[i] : min_tmp1;

    local_min[id] = min_tmp1 < min_tmp2 ? min_tmp1 : min_tmp2;

#if NUM_CORES > 1
    pi_cl_team_barrier();
#endif

    if (id == 0) {
        min_tmp1 = local_min[0];
        for (i = 1; i < NUM_CORES; i++)
            min_tmp1 = local_min[i] < min_tmp1 ? local_min[i] : min_tmp1;
        *min = min_tmp1;
    }

#if NUM_CORES > 1
    pi_cl_team_barrier();
#endif

    return 0;
}

#else   /* PLAY_PACKED */

static int vector_min_pulp_open_cluster(const play_fmt_t * restrict src, play_fmt_t * restrict min, const int len)
{
    int core_has_leftovers;
    play_fmt_t min_tmp1;
    play_fmt_t min_tmp2;
    int id;
    int i;

    id = pi_core_id();
    core_has_leftovers = (len % 2) & (id == (len / 2) % NUM_CORES);
    min_tmp1 = src[0];
    min_tmp2 = src[0];

    UNROLL_VEC(2)
    for (i = 2 * id; (i + 1) < len; i += 2 * NUM_CORES) {
        int idx1, idx2;
        play_fmt_t src1, src2;

        idx1 = i;
        idx2 = i + 1;
        src1 = src[idx1];
        src2 = src[idx2];

        min_tmp1 = src1 < min_tmp1 ? src1 : min_tmp1;
        min_tmp2 = src2 < min_tmp2 ? src2 : min_tmp2;
    }

    if (core_has_leftovers)
        min_tmp1 = src[len - 1] < min_tmp1 ? src[len - 1] : min_tmp1;

    local_min[id] = min_tmp1 < min_tmp2 ? min_tmp1 : min_tmp2;

#if NUM_CORES > 1
    pi_cl_team_barrier();
#endif

    if (id == 0) {
        min_tmp1 = local_min[0];
        for (i = 1; i < NUM_CORES; i++)
            min_tmp1 = local_min[i] < min_tmp1 ? local_min[i] : min_tmp1;
        *min = min_tmp1;
    }

#if NUM_CORES > 1
    pi_cl_team_barrier();
#endif

    return 0;
}

#endif  /* PLAY_PACKED */

#else   /* CLUSTER */

static int vector_min_pulp_open_fc(const play_fmt_t * restrict src, play_fmt_t * restrict min, const int len)
{
    play_fmt_t min_tmp;
    int i;

    min_tmp = src[0];
    for (i = 1; i < len; i++)
        min_tmp = src[i] < min_tmp ? src[i] : min_tmp;
    *min = min_tmp;

    return 0;
}

#endif  /* CLUSTER */

int vector_min_impl(const play_fmt_t * restrict src, play_fmt_t * restrict min, const int len)
{
    int ret;

#ifdef  CLUSTER
    ret = vector_min_pulp_open_cluster(src, min, len);
#else   /* CLUSTER */
    ret = vector_min_pulp_open_fc(src, min, len);
#endif  /* CLUSTER */

    return ret;
}
