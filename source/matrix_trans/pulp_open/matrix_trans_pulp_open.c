#include "internal/arch_interface.h"
#include "play.h"

#include "pmsis.h"

#ifdef  CLUSTER

#ifdef PLAY_PACKED

static int matrix_trans_pulp_open_cluster(const play_fmt_t * restrict src, play_fmt_t * restrict dst, const int dim_M, const int dim_N)
{
    int core_has_leftovers;
    int pair_start;
    int col_pairs;
    int pair_end;
    int block;
    int left;
    int id;
    int m, n, j;

    id = pi_core_id();
    col_pairs = dim_N / 2;
    block = col_pairs / NUM_CORES;
    left = col_pairs % NUM_CORES;
    pair_start = id * block + (id < left ? id : left);
    pair_end = pair_start + block + (id < left ? 1 : 0);
    core_has_leftovers = (dim_N % 2) & (id == col_pairs % NUM_CORES);

    for (j = pair_start; j < pair_end; j++) {
        const play_fmt_t *src0;
        const play_fmt_t *src1;
        play_fmt_t *dst0;
        play_fmt_t *dst1;

        n = 2 * j;
        src0 = &src[n];                 /* src[m][n], src[m][n + 1]         */
        src1 = &src[dim_N + n];         /* src[m + 1][n], src[m + 1][n + 1] */
        dst0 = &dst[n * dim_M];         /* dst[n][m]                        */
        dst1 = &dst[(n + 1) * dim_M];   /* dst[n + 1][m]                    */

        for (m = 0; (m + 1) < dim_M; m += 2) {
            play_fmt_packed_t r0, r1;

            r0 = *(const play_fmt_packed_t *) src0;
            r1 = *(const play_fmt_packed_t *) src1;
            src0 += 2 * dim_N;
            src1 += 2 * dim_N;

            *(play_fmt_packed_t *) &dst0[m] = __VSHUFFLE2(r0, r1, 0, 2);
            *(play_fmt_packed_t *) &dst1[m] = __VSHUFFLE2(r0, r1, 1, 3);
        }

        if (m < dim_M) {
            dst0[m] = src0[0];
            dst1[m] = src0[1];
        }
    }

    if (core_has_leftovers) {
        n = dim_N - 1;
        for (m = 0; m < dim_M; m++)
            dst[n * dim_M + m] = src[m * dim_N + n];
    }

#if NUM_CORES > 1
    pi_cl_team_barrier();
#endif

    return 0;
}

#else   /* PLAY_PACKED */

static int matrix_trans_pulp_open_cluster(const play_fmt_t * restrict src, play_fmt_t * restrict dst, const int dim_M, const int dim_N)
{
    int col_start;
    int num_ops;
    int col_end;
    int block;
    int left;
    int m, n;
    int ops;
    int id;

    id = pi_core_id();
    num_ops = dim_M / 2;
    block = dim_N / NUM_CORES;
    left = dim_N % NUM_CORES;
    col_start = id * block + (id < left ? id : left);
    col_end = col_start + block + (id < left ? 1 : 0);

    for (n = col_start; n < col_end; n++) {
        m = 0;
        for (ops = 0; ops < num_ops; ops++) {
            int idx1, idx2;
            play_fmt_t src1, src2;

            idx1 = m * dim_N + n;
            idx2 = (m + 1) * dim_N + n;
            src1 = src[idx1];
            src2 = src[idx2];

            dst[n * dim_M + m] = src1;
            dst[n * dim_M + (m + 1)] = src2;
            m += 2;
        }
    }

    if (dim_M % 2) {
        for (n = col_start; n < col_end; n++)
            dst[n * dim_M + (dim_M - 1)] = src[(dim_M - 1) * dim_N + n];
    }

#if NUM_CORES > 1
    pi_cl_team_barrier();
#endif

    return 0;
}

#endif  /* PLAY_PACKED */

#else   /* CLUSTER */

static int matrix_trans_pulp_open_fc(const play_fmt_t * restrict src, play_fmt_t * restrict dst, const int dim_M, const int dim_N)
{
    for (int m = 0; m < dim_M; m++)
        for (int n = 0; n < dim_N; n++)
            dst[n * dim_M + m] = src[m * dim_N + n];

    return 0;
}

#endif  /* CLUSTER */

int matrix_trans_impl(const play_fmt_t * restrict src, play_fmt_t * restrict dst, const int dim_M, const int dim_N)
{
    int ret;

#ifdef  CLUSTER
    ret = matrix_trans_pulp_open_cluster(src, dst, dim_M, dim_N);
#else   /* CLUSTER */
    ret = matrix_trans_pulp_open_fc(src, dst, dim_M, dim_N);
#endif  /* CLUSTER */

    return ret;
}
