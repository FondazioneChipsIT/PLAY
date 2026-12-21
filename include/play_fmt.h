#ifndef PLAY_FMT_H_
#define PLAY_FMT_H_

/*
 * Data format.
 *
 * Every kernel works on play_fmt_t, selected at build time with -DPLAY_FORMAT=<value>:
 *   PLAY_FMT_FP32  float      (default)
 *   PLAY_FMT_FP16  _Float16   IEEE binary16; scalar ops need Zhinx, packed ops Xcvhv
 *   PLAY_FMT_BF16  __bf16     bfloat16;      scalar ops need Xcvbf, packed ops Xcvbfv
 * The test build sets it from FORMAT=FP32|FP16|BF16 (test/common/arch_select.mk).
 */
#define PLAY_FMT_FP32 1
#define PLAY_FMT_FP16 2
#define PLAY_FMT_BF16 3

#ifndef PLAY_FORMAT
#define PLAY_FORMAT PLAY_FMT_FP32
#endif

#if PLAY_FORMAT == PLAY_FMT_FP32
typedef float play_fmt_t;
#define PLAY_FORMAT_NAME "FP32"
#elif PLAY_FORMAT == PLAY_FMT_FP16
#if defined(__GNUC__) && !defined(__clang__) && !defined(__FLT16_MANT_DIG__)
typedef float16 play_fmt_t;        /* pulp-gcc: SmallFloat binary16 (Xf16) */
#else
typedef _Float16 play_fmt_t;
#endif
#define PLAY_FORMAT_NAME "FP16"
#elif PLAY_FORMAT == PLAY_FMT_BF16
#if defined(__GNUC__) && !defined(__clang__) && !defined(__BF16_MANT_DIG__)
typedef float16alt play_fmt_t;     /* pulp-gcc: SmallFloat binary16alt = bfloat16 (Xf16alt) */
#else
typedef __bf16 play_fmt_t;
#endif
#define PLAY_FORMAT_NAME "BF16"
#else
#error "PLAY_FORMAT must be PLAY_FMT_FP32, PLAY_FMT_FP16 or PLAY_FMT_BF16"
#endif

/*
 * Explicit packed-SIMD kernels (PLAY_PACKED, cluster only): a pair of play_fmt_t in one 32-bit
 * register, the unit of the CORE-V packed instructions (Xcvhv, Xcvbfv). FP32 has no packed form.
 * The packed kernels read and write the buffers one pair at a time: every buffer passed to a kernel
 * of a PLAY_PACKED build must be 4-byte aligned (an odd number of elements is fine, an odd start
 * address is not).
 */
#ifdef PLAY_PACKED
#if PLAY_FORMAT == PLAY_FMT_FP32
#error "PLAY_PACKED requires PLAY_FMT_FP16 or PLAY_FMT_BF16"
#endif
typedef play_fmt_t play_fmt_packed_t __attribute__((vector_size(4)));
#endif  /* PLAY_PACKED */

#endif  /* PLAY_FMT_H_ */
