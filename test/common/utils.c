#include "utils.h"

#include <math.h>

#ifdef TARGET_IS_SPATZ
#include "snrt.h"
#include "printf.h"
#elif TARGET_IS_PULP_OPEN
#include "pmsis.h"
#elif TARGET_IS_MAGIA
#include "tile.h"
#include "fsync.h"
#include "eventunit.h"
#endif  /* TARGET_IS_ */

void *my_alloc(const int bytes)
{
#ifdef TARGET_IS_SPATZ
    return snrt_l1alloc(bytes);
#elif TARGET_IS_PULP_OPEN
#ifdef  CLUSTER
    return pi_cl_l1_malloc((void *) 0, bytes);
#else   /* CLUSTER */
    return pi_fc_l1_malloc(bytes);
#endif  /* CLUTER */
#elif TARGET_IS_MAGIA
    return l1_alloc(bytes);
#endif  /* TARGET_IS_ */
}

void barrier()
{
#ifdef TARGET_IS_SPATZ
    snrt_cluster_hw_barrier();
#elif TARGET_IS_PULP_OPEN
#if NUM_CORES > 1
    pi_cl_team_barrier();
#endif  /* NUM_CORES */
#elif TARGET_IS_MAGIA
    fsync_sync_global();
    eu_fsync_wait(WFE);
#endif  /* TARGET_IS_ */
}

bool is_master_core()
{
#ifdef TARGET_IS_SPATZ
    return snrt_cluster_core_idx() == 0;
#elif TARGET_IS_PULP_OPEN
    return pi_core_id() == 0;
#elif TARGET_IS_MAGIA
    return get_hartid() == 0;
#endif  /* TARGET_IS_ */
}

bool scalar_compare(const play_fmt_t val_a, const play_fmt_t val_b)
{
    float abs_diff;
    float toll;

    abs_diff = fabsf((float) val_a - (float) val_b);
    toll = TOLL_ABS + TOLL_REL * fabsf((float) val_b);
    if (!(abs_diff <= toll))
        return false;

    return true;
}

bool vector_compare(const play_fmt_t *vec_a, const play_fmt_t *vec_b, const int len)
{
    float abs_diff;
    float toll;

    for (int i = 0; i < len; i++) {
        abs_diff = fabsf((float) vec_a[i] - (float) vec_b[i]);
        toll = TOLL_ABS + TOLL_REL * fabsf((float) vec_b[i]);
        if (!(abs_diff <= toll))
            return false;
    }

    return true;
}

bool vector_compare_abs(const play_fmt_t *vec_a, const play_fmt_t *vec_b, const int len)
{
    float abs_diff;
    float toll;

    for (int i = 0; i < len; i++) {
        abs_diff = fabsf(fabsf((float) vec_a[i]) - fabsf((float) vec_b[i]));
        toll = TOLL_ABS + TOLL_REL * fabsf((float) vec_b[i]);
        if (!(abs_diff <= toll)) {
#ifdef  PRINT_DATA
            printf("abs_diff = %f\n", abs_diff);
#endif  /* PRINT_DATA */
            return false;
        }
    }

    return true;
}

bool matrix_compare(const play_fmt_t *mat_a, const play_fmt_t *mat_b, const int rows, const int cols)
{
    float abs_diff;
    float toll;

    for (int r = 0; r < rows; r++) {
        for (int c = 0; c < cols; c++) {
            abs_diff = fabsf((float) mat_a[r * cols + c] - (float) mat_b[r * cols + c]);
            toll = TOLL_ABS + TOLL_REL * fabsf((float) mat_b[r * cols + c]);
            if (!(abs_diff <= toll))
                return false;
        }
    }

    return true;
}

bool matrix_compare_abs(const play_fmt_t *mat_a, const play_fmt_t *mat_b, const int rows, const int cols)
{
    float abs_diff;
    float toll;

    for (int r = 0; r < rows; r++) {
        for (int c = 0; c < cols; c++) {
            abs_diff = fabsf(fabsf((float) mat_a[r * cols + c]) - fabsf((float) mat_b[r * cols + c]));
            toll = TOLL_ABS + TOLL_REL * fabsf((float) mat_b[r * cols + c]);
            if (!(abs_diff <= toll)) {
#ifdef  PRINT_DATA
                printf("abs_diff = %f\n", abs_diff);
#endif  /* PRINT_DATA */
                return false;
            }
        }
    }

    return true;
}

#ifdef  PRINT_DATA

void scalar_print(const play_fmt_t val, const char *str)
{
    printf("Scalar %s\t= %.4f\n", str, (float) val);
}

void vector_print(const play_fmt_t *vec, const int len, const char *str)
{
    printf("Vector %s\t= [ ", str);
    for (int i = 0; i < (len - 1); i++)
        printf("%.4f, ", (float) vec[i]);
    printf("%.4f ]\n", (float) vec[len - 1]);
}

void matrix_print(const play_fmt_t *mat, const int rows, const int cols, const char *str)
{
    printf("Matrix %s:\n", str);
    printf("[\n");
    for (int r = 0; r < rows; r++) {
        for (int c = 0; c < (cols - 1); c++)
            printf("%.4f,  ", (float) mat[r * cols + c]);
        printf("%.4f;\n", (float) mat[r * cols + (cols - 1)]);
    }
    printf("]\n");
}

#endif  /* PRINT_DATA */

#if TARGET_IS_SPATZ

unsigned long get_cycle()
{
    return read_csr(mcycle);
}

#ifdef  PARK_IDLE_HARTS

/*
 * The Spatz cluster always has two core complexes. With NUM_CC=1 both harts
 * get core index 0 and the same stack, and run main() side by side. On GVSoC
 * they are not cycle-locked and end up corrupting each other's stack, so the
 * harts beyond NUM_CC are parked here instead (main is wrapped at link time
 * with -Wl,--wrap=main). A parked hart keeps answering the cluster hardware
 * barrier, used by the kernels, without touching the stack.
 */
int __real_main(void);

int __wrap_main(void)
{
    if (snrt_hartid() >= NUM_CC) {
        volatile uint32_t *barrier_reg = (volatile uint32_t *) _snrt_barrier_reg_ptr();

        while (1)
            (void) *barrier_reg;
    }

    return __real_main();
}

#endif  /* PARK_IDLE_HARTS */

#endif  /* TARGET_IS_SPATZ */
