#include "internal/arch_interface.h"
#include "play.h"

#include "pmsis.h"

#if CLUSTER

#ifdef PLAY_PACKED

static int vector_axpy_pulp_open_cluster(const play_fmt_t * restrict src_a, const play_fmt_t * restrict src_b, const play_fmt_t alpha, play_fmt_t * restrict dst, const int len)
{
    const play_fmt_packed_t * restrict src_a_packed;
    const play_fmt_packed_t * restrict src_b_packed;
    play_fmt_packed_t * restrict dst_packed;
    play_fmt_packed_t alpha_packed;
    int core_has_leftovers;
    int num_pairs;
    int id;
    int i;

    id = pi_core_id();
    num_pairs = len / 2;
    core_has_leftovers = (len % 4) & (id == (len / 4) % NUM_CORES);
    src_a_packed = (const play_fmt_packed_t *) src_a;
    src_b_packed = (const play_fmt_packed_t *) src_b;
    dst_packed = (play_fmt_packed_t *) dst;
    alpha_packed[0] = alpha;
    alpha_packed[1] = alpha;

    for (i = 2 * id; (i + 1) < num_pairs; i += 2 * NUM_CORES) {
        int idx1, idx2;
        play_fmt_packed_t a1, a2;
        play_fmt_packed_t b1, b2;

        idx1 = i;
        idx2 = i + 1;
        a1 = src_a_packed[idx1];
        b1 = src_b_packed[idx1];
        a2 = src_a_packed[idx2];
        b2 = src_b_packed[idx2];

        dst_packed[idx1] = a1 * alpha_packed + b1;
        dst_packed[idx2] = a2 * alpha_packed + b2;
    }

    if (core_has_leftovers)
        for (i = len - (len % 4); i < len; i++)
            dst[i] = src_a[i] * alpha + src_b[i];

#if NUM_CORES > 1
    pi_cl_team_barrier();
#endif

    return 0;
}

#else   /* PLAY_PACKED */

static int vector_axpy_pulp_open_cluster(const play_fmt_t * restrict src_a, const play_fmt_t * restrict src_b, const play_fmt_t alpha, play_fmt_t * restrict dst, const int len)
{
    int core_has_leftovers;
    int id;
    int i;

    id = pi_core_id();
    core_has_leftovers = (len % 2) & (id == (len / 2) % NUM_CORES);

    UNROLL_VEC(2)
    for (i = 2 * id; (i + 1) < len; i += 2 * NUM_CORES) {
        int idx1, idx2;
        play_fmt_t a1, a2;
        play_fmt_t b1, b2;

        idx1 = i;
        idx2 = i + 1;
        a1 = src_a[idx1];
        b1 = src_b[idx1];
        a2 = src_a[idx2];
        b2 = src_b[idx2];

        dst[idx1] = a1 * alpha + b1;
        dst[idx2] = a2 * alpha + b2;
    }

    if (core_has_leftovers)
        dst[len - 1] = src_a[len - 1] * alpha + src_b[len - 1];

#if NUM_CORES > 1
    pi_cl_team_barrier();
#endif

    return 0;
}

#endif  /* PLAY_PACKED */

#else   /* CLUSTER */

static int vector_axpy_pulp_open_fc(const play_fmt_t * restrict src_a, const play_fmt_t * restrict src_b, const play_fmt_t alpha, play_fmt_t * restrict dst, const int len)
{
    for (int i = 0; i < len; i++)
        dst[i] = src_a[i] * alpha + src_b[i];

    return 0;
}

#endif  /* CLUSTER */

int vector_axpy_impl(const play_fmt_t * restrict src_a, const play_fmt_t * restrict src_b, const play_fmt_t alpha, play_fmt_t * restrict dst, const int len)
{
    int ret;

#if CLUSTER
    ret = vector_axpy_pulp_open_cluster(src_a, src_b, alpha, dst, len);
#else
    ret = vector_axpy_pulp_open_fc(src_a, src_b, alpha, dst, len);
#endif

    return ret;
}
