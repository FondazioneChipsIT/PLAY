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

# Data format: FP32 (default), FP16, BF16. The narrow formats are  pulp_open only and need a clang toolchain whose
# -march (from PULP_ARCH_CFLAGS) carries  Zhinx / Xcvhv (FP16) or Xcvbf / Xcvbfv (BF16).
FORMAT ?= FP32
ifeq ($(filter $(FORMAT),FP32 FP16 BF16),)
$(error Invalid FORMAT: $(FORMAT) (use FP32, FP16 or BF16))
endif
ifneq ($(FORMAT),FP32)
ifneq ($(TARGET),PULP_OPEN)
$(error FORMAT=$(FORMAT) is supported only with TARGET=PULP_OPEN)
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
