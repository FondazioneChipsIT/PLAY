# -----------------------------------------------------------------------------
# VARIABLEs
# -----------------------------------------------------------------------------
CURRENT_DIR := $(shell pwd)

SRC_DIR_REL = ../../source/linalg_svd/ ../../source/linalg_svd_jacobi/ ../../source/linalg_svd_lsv/ ../../source/matrix_mul_trans_A/
INC_DIR_REL = ../../include
DATA_DIR_REL = test_data
COMMON_DIR_REL = ../common

SRC_DIR = $(foreach dir, $(SRC_DIR_REL), $(abspath $(CURRENT_DIR)/$(dir)))
INC_DIR = $(abspath $(CURRENT_DIR)/$(INC_DIR_REL))
DATA_DIR = $(abspath $(CURRENT_DIR)/$(DATA_DIR_REL))
COMMON_DIR = $(abspath $(CURRENT_DIR)/$(COMMON_DIR_REL))

APP = linalg-svd-test
include ../common/arch_select.mk

# Collect only top-level SRC_DIR .c files (the arch implementation is added by add_arch_impl)
SRC_SRCS := $(foreach dir, $(SRC_DIR), $(wildcard $(dir)/*.c))
APP_SRCS := $(SRC_SRCS) $(wildcard $(COMMON_DIR)/*.c)

# Append the appropriate arch implementation
$(call add_arch_impl,linalg_svd)
$(call add_arch_impl,linalg_svd_jacobi)
$(call add_arch_impl,linalg_svd_lsv)
$(call add_arch_impl,matrix_mul_trans_A)


# -----------------------------------------------------------------------------
# FLAGs
# -----------------------------------------------------------------------------
ifdef PRINT_DATA
APP_CFLAGS += -DPRINT_DATA
endif

ifdef STATS
APP_CFLAGS += -DSTATS
endif

ifdef PACKED
APP_CFLAGS += -DPLAY_PACKED
endif

# 16-bit formats: the Jacobi rotations, with the matrix stored in 16 bit, reach about 1% on the
# eigenvalues after the 7 sweeps the algorithm takes (FP32 reaches 1e-5)
ifneq ($(or $(FORMAT),FP32),FP32)
APP_CFLAGS += -DTOLL_ABS=0.1f -DTOLL_REL=0.01f
endif

# BF16 does not reach the tolerance on this test: the Jacobi step on the Gram matrix converges, but
# with 8 bits of mantissa the singular vectors of close singular values mix (U and V, S is fine)
ifeq ($(FORMAT),BF16)
$(warning linalg_svd is not accurate with FORMAT=BF16: the test is expected to fail)
endif

ifdef ENABLE_LOGGING
APP_CFLAGS += -DENABLE_LOGGING
endif

# -----------------------------------------------------------------------------
# TARGETs
# -----------------------------------------------------------------------------
ifeq ($(TARGET), PULP_OPEN)
include pulp-open/Makefile
else ifeq ($(TARGET), SPATZ)
include spatz/Makefile
else ifeq ($(TARGET), MAGIA)
include magia/Makefile
else
$(error Invalid TARGET: $(TARGET))
endif
