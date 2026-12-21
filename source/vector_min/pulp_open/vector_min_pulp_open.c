#include "internal/arch_interface.h"
#include "play.h"

#include "pmsis.h"

#ifdef CLUSTER

PI_L1 play_fmt_t local_min[NUM_CORES];

#ifdef PLAY_PACKED

#define MIN2(a, b)  __FMIN2((a), (b))   /* pulp-sdk builtins: cv.vfmin / vfmin on the packed format */

static int vector_min_pulp_open_cluster(const play_fmt_t * restrict src, play_fmt_t * restrict min, const int len)
{
    const play_fmt_packed_t *src2;
    play_fmt_packed_t min2;
    play_fmt_t min_tmp;
    int block;
    int start;
    int left;
    int end;
    int id;
    int i;

    id = pi_core_id();
    block = len / NUM_CORES;
    left = len % NUM_CORES;
    start = id * block + (id < left ? id : left);
    end = start + block + (id < left ? 1 : 0);
    min_tmp = src[start];

    i = start;
    if (i & 1)
        i++;

    min2[0] = min_tmp;
    min2[1] = min_tmp;
    src2 = (const play_fmt_packed_t *) &src[i];

    for (; (i + 3) < end; i += 4) {
        play_fmt_packed_t src_a, src_b;

        src_a = src2[0];
        src_b = src2[1];
        src2 += 2;

        min2 = MIN2(min2, src_a);
        min2 = MIN2(min2, src_b);
    }

    min_tmp = min2[0] < min2[1] ? min2[0] : min2[1];

    for (; i < end; i++) {
        if (src[i] < min_tmp)
            min_tmp = src[i];
    }

    local_min[id] = min_tmp;

#if NUM_CORES > 1
    pi_cl_team_barrier();
#endif

    if (id != 0) {
        /* Only master core finds absolute minimum */
        goto exit;
    }

    *min = local_min[0];
    for (int i = 1; i < NUM_CORES; i++) {
        if (local_min[i] < *min)
            *min = local_min[i];
    }

exit:

#if NUM_CORES > 1
    pi_cl_team_barrier();
#endif

    return 0;
}

#else   /* PLAY_PACKED */

static int vector_min_pulp_open_cluster(const play_fmt_t * restrict src, play_fmt_t * restrict min, const int len)
{
    play_fmt_t min_tmp1;
    play_fmt_t min_tmp2;
    int id;
    int i;

    id = pi_core_id();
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

    if ((len % 2) && (id == (len / 2) % NUM_CORES))
        min_tmp1 = src[len - 1] < min_tmp1 ? src[len - 1] : min_tmp1;

    local_min[id] = min_tmp1 < min_tmp2 ? min_tmp1 : min_tmp2;

#if NUM_CORES > 1
    pi_cl_team_barrier();
#endif

    if (id != 0) {
        /* Only master core finds absolute minimum */
        goto exit;
    }

    *min = local_min[0];
    for (int i = 1; i < NUM_CORES; i++) {
        if (local_min[i] < *min)
            *min = local_min[i];
    }

exit:

#if NUM_CORES > 1
    pi_cl_team_barrier();
#endif

    return 0;
}

#endif  /* PLAY_PACKED */

#else   /* CLUSTER */

static int vector_min_pulp_open_fc(const play_fmt_t * restrict src, play_fmt_t * restrict min, const int len)
{
    *min = src[0];
    for (int i = 1; i < len; i++) {
        if (src[i] < *min)
            *min = src[i];
    }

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
