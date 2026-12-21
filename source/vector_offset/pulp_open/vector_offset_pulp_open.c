#include "internal/arch_interface.h"
#include "play.h"

#include "pmsis.h"

#if CLUSTER

#ifdef PLAY_PACKED

static int vector_offset_pulp_open_cluster(const play_fmt_t * restrict src, const play_fmt_t offset, play_fmt_t * restrict dst, const int len)
{
    const play_fmt_packed_t * restrict src_packed;
    play_fmt_packed_t * restrict dst_packed;
    play_fmt_packed_t offset_packed;
    int core_has_leftovers;
    int num_pairs;
    int id;
    int i;

    id = pi_core_id();
    num_pairs = len / 2;
    core_has_leftovers = (len % 4) & (id == (len / 4) % NUM_CORES);
    src_packed = (const play_fmt_packed_t *) src;
    dst_packed = (play_fmt_packed_t *) dst;
    offset_packed[0] = offset;
    offset_packed[1] = offset;

    for (i = 2 * id; (i + 1) < num_pairs; i += 2 * NUM_CORES) {
        int idx1, idx2;
        play_fmt_packed_t src1, src2;

        idx1 = i;
        idx2 = i + 1;
        src1 = src_packed[idx1];
        src2 = src_packed[idx2];

        dst_packed[idx1] = src1 + offset_packed;
        dst_packed[idx2] = src2 + offset_packed;
    }

    if (core_has_leftovers)
        for (i = len - (len % 4); i < len; i++)
            dst[i] = src[i] + offset;

#if NUM_CORES > 1
    pi_cl_team_barrier();
#endif

    return 0;
}

#else   /* PLAY_PACKED */

static int vector_offset_pulp_open_cluster(const play_fmt_t * restrict src, const play_fmt_t offset, play_fmt_t * restrict dst, const int len)
{
    int core_has_leftovers;
    int id;
    int i;

    id = pi_core_id();
    core_has_leftovers = (len % 2) & (id == (len / 2) % NUM_CORES);

    UNROLL_VEC(2)
    for (i = 2 * id; (i + 1) < len; i += 2 * NUM_CORES) {
        int idx1, idx2;
        play_fmt_t src1, src2;

        idx1 = i;
        idx2 = i + 1;
        src1 = src[idx1];
        src2 = src[idx2];

        dst[idx1] = src1 + offset;
        dst[idx2] = src2 + offset;
    }

    if (core_has_leftovers)
        dst[len - 1] = src[len - 1] + offset;

#if NUM_CORES > 1
    pi_cl_team_barrier();
#endif

    return 0;
}

#endif  /* PLAY_PACKED */

#else   /* CLUSTER */

static int vector_offset_pulp_open_fc(const play_fmt_t * restrict src, const play_fmt_t offset, play_fmt_t * restrict dst, const int len)
{
    for (int i = 0; i < len; i++)
        dst[i] = src[i] + offset;

    return 0;
}

#endif  /* CLUSTER */

int vector_offset_impl(const play_fmt_t * restrict src, const play_fmt_t offset, play_fmt_t * restrict dst, const int len)
{
    int ret;

#if CLUSTER
    ret = vector_offset_pulp_open_cluster(src, offset, dst, len);
#else
    ret = vector_offset_pulp_open_fc(src, offset, dst, len);
#endif

    return ret;
}
