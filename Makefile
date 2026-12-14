ECO_BUILD_DIR := AssemblyFiles/EcoOS/aarch64_gcc_13_2_1
KERNEL_DIR := MySimpleEcoOS/$(ECO_BUILD_DIR)
LAB_COMPONENTS := Eco.MemoryManager1Lab Eco.Mutex1Lab Eco.Semaphore1Lab Eco.TaskScheduler1Lab

export ECO_FRAMEWORK ?= $(abspath ../.eco/Eco.Framework_20261201)
export ECO_TOOLCHAIN ?= $(abspath ../.eco/toolchains)

ARM_GCC := $(ECO_TOOLCHAIN)/arm-gnu-toolchain-13.2.rel1-darwin-arm64-aarch64-none-elf/bin/aarch64-none-elf-gcc
TOOLCHAIN ?= $(dir $(wildcard $(ARM_GCC)))
TOOLCHAIN_OPTION := $(if $(TOOLCHAIN),TOOLCHAIN="$(TOOLCHAIN)")

.PHONY: all run $(LAB_COMPONENTS)

all: $(LAB_COMPONENTS)
	$(MAKE) -B -C $(KERNEL_DIR) $(TOOLCHAIN_OPTION) Pi3-64
	test -s $(KERNEL_DIR)/kernel8.img

$(LAB_COMPONENTS):
	$(MAKE) -C $@/$(ECO_BUILD_DIR) $(TOOLCHAIN_OPTION) all

run: all
	cd $(KERNEL_DIR) && bash run.sh
