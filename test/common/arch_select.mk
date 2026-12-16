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
