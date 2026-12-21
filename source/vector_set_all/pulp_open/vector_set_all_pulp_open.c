#include "internal/arch_interface.h"
#include "play.h"

#include "pmsis.h"

#if CLUSTER

#ifdef PLAY_PACKED

static int vector_set_all_pulp_open_cluster(play_fmt_t * restrict vec, const play_fmt_t val, const int len)
{
    play_fmt_packed_t * restrict vec_packed;
    play_fmt_packed_t val_packed;
    int core_has_leftovers;
    int num_pairs;
    int id;
    int i;

    id = pi_core_id();
    num_pairs = len / 2;
    core_has_leftovers = (len % 4) & (id == (len / 4) % NUM_CORES);
    vec_packed = (play_fmt_packed_t *) vec;
    val_packed[0] = val;
    val_packed[1] = val;

    /* CV32E40P hardware loops need at least three instructions: unrolled by 2, the two packed stores
     * become four and need no nop. gcc 7 ignores the pragma, so the gcc code is unchanged. */
    UNROLL(2)
    for (i = 2 * id; (i + 1) < num_pairs; i += 2 * NUM_CORES) {
        int idx1, idx2;

        idx1 = i;
        idx2 = i + 1;
        vec_packed[idx1] = val_packed;
        vec_packed[idx2] = val_packed;
    }

    if (core_has_leftovers)
        for (i = len - (len % 4); i < len; i++)
            vec[i] = val;

#if NUM_CORES > 1
    pi_cl_team_barrier();
#endif

    return 0;
}

#else   /* PLAY_PACKED */

static int vector_set_all_pulp_open_cluster(play_fmt_t * restrict vec, const play_fmt_t val, const int len)
{
    int core_has_leftovers;
    int id;
    int i;

    id = pi_core_id();
    core_has_leftovers = (len % 2) & (id == (len / 2) % NUM_CORES);

    UNROLL_VEC(2)
    for (i = 2 * id; (i + 1) < len; i += 2 * NUM_CORES) {
        int idx1, idx2;

        idx1 = i;
        idx2 = i + 1;
        vec[idx1] = val;
        vec[idx2] = val;
    }

    if (core_has_leftovers)
        vec[len - 1] = val;

#if NUM_CORES > 1
    pi_cl_team_barrier();
#endif

    return 0;
}

#endif  /* PLAY_PACKED */

#else   /* CLUSTER */

static int vector_set_all_pulp_open_fc(play_fmt_t * restrict vec, const play_fmt_t val, const int len)
{
    for (int i = 0; i < len; i++)
        vec[i] = val;

    return 0;
}

#endif  /* CLUSTER */

int vector_set_all_impl(play_fmt_t * restrict vec, const play_fmt_t val, const int len)
{
    int ret;

#if CLUSTER
    ret = vector_set_all_pulp_open_cluster(vec, val, len);
#else
    ret = vector_set_all_pulp_open_fc(vec, val, len);
#endif

    return ret;
}
