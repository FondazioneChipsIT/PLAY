# Helper makefile fragment to centralize selection of arch-specific
# implementation files.
#
# Usage (from test/*/Makefile):
#   include ../common/arch_select.mk
#   # Register the arch implementation for this kernel:
#   $(call add_arch_impl,vector_mul)

# Determine arch suffix based on TARGET. Defaults to empty.
ifeq ($(TARGET),PULP_OPEN)
ARCH_SUFFIX = pulp_open
else ifeq ($(TARGET),SPATZ)
ARCH_SUFFIX = spatz
else ifeq ($(TARGET),MAGIA)
ARCH_SUFFIX = magia
else
ARCH_SUFFIX =
endif

# call: $(call add_arch_impl,vector_mul)
# Appends the arch implementation file source/<kernel>/<arch>/<kernel>_<arch>.c
# to APP_SRCS and the kernel to ARCH_KERNELS using $(eval).
add_arch_impl = $(eval APP_SRCS += $(abspath $(CURRENT_DIR)/../../source/$(1)/$(ARCH_SUFFIX)/$(1)_$(ARCH_SUFFIX).c)) \
                $(eval ARCH_KERNELS += $(1))

# Data format: FP32 (default), FP16, BF16. The narrow formats need a toolchain whose -march carries the 16-bit
# float extensions (clang: Zhinx / Xcvhv for FP16, Xcvbf / Xcvbfv for BF16; pulp-gcc: Xf16 / Xf16alt): the
# pulp_open build (PULP_ARCH_CFLAGS) and the MAGIA cluster build (magia-sdk). The Spatz kernels are FP32 only.
FORMAT ?= FP32
ifeq ($(filter $(FORMAT),FP32 FP16 BF16),)
$(error Invalid FORMAT: $(FORMAT) (use FP32, FP16 or BF16))
endif
ifneq ($(FORMAT),FP32)
ifeq ($(filter $(TARGET),PULP_OPEN MAGIA),)
$(error FORMAT=$(FORMAT) is supported only with TARGET=PULP_OPEN or TARGET=MAGIA)
endif
ifdef USE_SPATZ
$(error FORMAT=$(FORMAT) is not supported on Spatz (use USE_CLUSTER=1))
endif
endif

# The explicit packed-SIMD kernels exist in the pulp_open implementations and in the MAGIA cluster tasks
ifdef PACKED
ifeq ($(filter $(TARGET),PULP_OPEN MAGIA),)
$(error PACKED=1 is supported only with TARGET=PULP_OPEN or TARGET=MAGIA)
endif
ifdef USE_SPATZ
$(error PACKED=1 is not supported on Spatz (use USE_CLUSTER=1))
endif
endif
APP_CFLAGS += -DPLAY_FORMAT=PLAY_FMT_$(FORMAT)

# Copy loops stay loops: no memcpy() call synthesized by the compiler (no kernel calls memcpy explicitly).
ifeq ($(TARGET),PULP_OPEN)
APP_CFLAGS += -fno-builtin-memcpy
endif

# Packed-SIMD autovectorization of the narrow formats (clang only), off by default.
# PLAY_VECTORIZE switches on UNROLL_VEC (play.h) in the kernels.
ifdef VECTORIZE
APP_CFLAGS += -mno-strict-align -mllvm -riscv-xcv-packed-fp-vectorize -DPLAY_VECTORIZE
endif
