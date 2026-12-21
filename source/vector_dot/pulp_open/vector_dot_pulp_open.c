#include "internal/arch_interface.h"
#include "play.h"

#include "pmsis.h"

#ifdef CLUSTER

PI_L1 float local_dot[NUM_CORES];

#ifdef PLAY_PACKED

static int vector_dot_pulp_open_cluster(const play_fmt_t * restrict src_a, const play_fmt_t * restrict src_b, play_fmt_t * restrict dst, const int len)
{
    const play_fmt_packed_t * restrict src_a_packed;
    const play_fmt_packed_t * restrict src_b_packed;
    play_fmt_packed_t dot_tmp1_packed;
    play_fmt_packed_t dot_tmp2_packed;
    int core_has_leftovers;
    float dot_tmp1;
    float dot_tmp2;
    int num_pairs;
    int id;
    int i;

    id = pi_core_id();
    num_pairs = len / 2;
    core_has_leftovers = (len % 4) & (id == (len / 4) % NUM_CORES);
    src_a_packed = (const play_fmt_packed_t *) src_a;
    src_b_packed = (const play_fmt_packed_t *) src_b;
    dot_tmp1_packed[0] = 0;
    dot_tmp1_packed[1] = 0;
    dot_tmp2_packed[0] = 0;
    dot_tmp2_packed[1] = 0;
    dot_tmp1 = 0;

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

        dot_tmp1_packed += a1 * b1;
        dot_tmp2_packed += a2 * b2;
    }

    if (core_has_leftovers)
        for (i = len - (len % 4); i < len; i++)
            dot_tmp1 += src_a[i] * src_b[i];

    dot_tmp1_packed += dot_tmp2_packed;
    dot_tmp2 = dot_tmp1_packed[0] + dot_tmp1_packed[1];
    local_dot[id] = dot_tmp1 + dot_tmp2;

#if NUM_CORES > 1
    pi_cl_team_barrier();
#endif

    if (id == 0) {
        dot_tmp1 = 0;
        for (i = 0; i < NUM_CORES; i++)
            dot_tmp1 += local_dot[i];
        *dst = dot_tmp1;
    }

#if NUM_CORES > 1
    pi_cl_team_barrier();
#endif

    return 0;
}

#else   /* PLAY_PACKED */

static int vector_dot_pulp_open_cluster(const play_fmt_t * restrict src_a, const play_fmt_t * restrict src_b, play_fmt_t * restrict dst, const int len)
{
    int core_has_leftovers;
    float dot_tmp1;
    float dot_tmp2;
    int id;
    int i;

    id = pi_core_id();
    core_has_leftovers = (len % 2) & (id == (len / 2) % NUM_CORES);
    dot_tmp1 = 0;
    dot_tmp2 = 0;

    UNROLL_VEC(2)
    for (i = 2 * id; (i + 1) < len; i += 2 * NUM_CORES) {
        int idx1, idx2;
        float a1, a2;
        float b1, b2;

        idx1 = i;
        idx2 = i + 1;
        a1 = src_a[idx1];
        b1 = src_b[idx1];
        a2 = src_a[idx2];
        b2 = src_b[idx2];

        dot_tmp1 += a1 * b1;
        dot_tmp2 += a2 * b2;
    }

    if (core_has_leftovers)
        dot_tmp1 += src_a[len - 1] * src_b[len - 1];

    local_dot[id] = dot_tmp1 + dot_tmp2;

#if NUM_CORES > 1
    pi_cl_team_barrier();
#endif

    if (id == 0) {
        dot_tmp1 = 0;
        for (i = 0; i < NUM_CORES; i++)
            dot_tmp1 += local_dot[i];
        *dst = dot_tmp1;
    }

#if NUM_CORES > 1
    pi_cl_team_barrier();
#endif

    return 0;
}

#endif  /* PLAY_PACKED */

#else   /* CLUSTER */

static int vector_dot_pulp_open_fc(const play_fmt_t * restrict src_a, const play_fmt_t * restrict src_b, play_fmt_t * restrict dst, const int len)
{
    float dot_tmp;

    dot_tmp = 0;
    for (int i = 0; i < len; i++)
        dot_tmp += src_a[i] * src_b[i];
    *dst = dot_tmp;

    return 0;
}

#endif  /* CLUSTER */

int vector_dot_impl(const play_fmt_t * restrict src_a, const play_fmt_t * restrict src_b, play_fmt_t * restrict dst, const int len)
{
    int ret;

#ifdef CLUSTER
    ret = vector_dot_pulp_open_cluster(src_a, src_b, dst, len);
#else
    ret = vector_dot_pulp_open_fc(src_a, src_b, dst, len);
#endif

    return ret;
}
