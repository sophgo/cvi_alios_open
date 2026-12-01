CPRE := @
ifeq ($(V),1)
CPRE :=
VERB := --verbose
endif
HOST_TOOLS := $(CURDIR)/../../host-tools/Xuantie-900-gcc-elf-newlib-x86_64-V2.6.1/bin
BOARD ?= cv1900b_qfn
BOARD_PATH:=../../boards/$(BOARD)
BOOT_YAML_PATH:=../../components/chip/chip_cv190x

.PHONY:startup
startup: all

all:
	@cp ${BOOT_YAML_PATH}/package.yaml ${BOOT_YAML_PATH}/package.yaml.bak
	@cp ${BOOT_YAML_PATH}/package.boot.yaml ${BOOT_YAML_PATH}/package.yaml
	$(CPRE) scons $(VERB) -j$(NPROC)
	@echo YoC SDK Done
	@mv ${BOOT_YAML_PATH}/package.yaml.bak ${BOOT_YAML_PATH}/package.yaml

.PHONY:install
install:
	@echo install boot $(BOARD)
	$(CPRE) cp boot.bin ${BOARD_PATH}/bootimgs/boot
	$(CPRE) cp boot.elf ${BOARD_PATH}/bootimgs/boot.elf

.PHONY:clean
clean:
	$(CPRE) rm yoc_sdk boot.* out -rf
	$(CPRE) find . -name "*.[od]" -delete
	$(CPRE) rm -rf generated
