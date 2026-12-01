/*
 * Copyright (C) Cvitek Co., Ltd. 2019-2021. All rights reserved.
 *
 * File Name: tpu_platform.h
 * Description: hw driver header file
 */

#ifndef __TPU_PLATFORM_H__
#define __TPU_PLATFORM_H__
#ifdef __cplusplus
extern "C" {
#endif

#include "tpu_core.h"

struct CMD_ID_NODE {
	unsigned int bd_cmd_id;
	unsigned int tdma_cmd_id;
};

struct TPU_PLATFORM_CFG {
	uintptr_t iomem_tdmaBase;
	uintptr_t iomem_tiuBase;
	uint32_t pmubuf_size;
	uint64_t pmubuf_addr_p;
};

struct tpu_tee_load_info {
	//ree
	uint64_t cmdbuf_addr_ree;
	uint32_t cmdbuf_len_ree;
	uint64_t weight_addr_ree;
	uint32_t weight_len_ree;
	uint64_t neuron_addr_ree;

	//tee
	uint64_t dmabuf_addr_tee;
};

enum TPU_SEC_SMCCALL {
	TPU_SEC_SMC_LOADCMD = 0x1001,
	TPU_SEC_SMC_RUN,
	TPU_SEC_SMC_WAIT,
};

#define TPU_IRQ_1		(75)
#define TPU_IRQ_2		(76)

int platform_tpu_get_info(struct tpu_hw_info *info);
int platform_loadcmdbuf_tee(struct cvi_tpu_device *ndev, struct tpu_tee_load_info *p_info);
int platform_run_dmabuf_tee(struct cvi_tpu_device *ndev, struct tpu_tee_submit_info *p_info);
int platform_unload_tee(struct cvi_tpu_device *ndev, uint64_t paddr, uint64_t size);

void platform_tdma_irq(struct cvi_tpu_device *ndev);
int platform_run_dmabuf(struct cvi_tpu_device *ndev, void *dmabuf_v, uint64_t dmabuf_p);

int platform_tpu_suspend(struct cvi_tpu_device *ndev);
int platform_tpu_resume(struct cvi_tpu_device *ndev);
int platform_tpu_open(struct cvi_tpu_device *ndev);
int platform_tpu_reset(struct cvi_tpu_device *ndev);
int platform_tpu_init(struct cvi_tpu_device *ndev);
void platform_tpu_deinit(struct cvi_tpu_device *ndev);
void platform_tpu_spll_divide(struct cvi_tpu_device *ndev, u32 div);
int platform_tpu_probe_setting(struct cvi_tpu_device *ndev);
int platform_run_pio(struct cvi_tpu_device *ndev, struct tpu_tdma_pio_info *info);
void platform_clear_int(struct cvi_tpu_device *ndev);
void disable_tdma_enable_bit(void);

#define tpu_readl(addr) \
    ({ unsigned int __v = (*(volatile unsigned int *) (addr)); __v; })

#define tpu_writel(addr,b) ((*(volatile unsigned int *) (addr)) = (b))

#define RAW_READ32(addr) tpu_readl(addr)
#define RAW_WRITE32(addr, value) tpu_writel(addr,value)

#ifdef __cplusplus
}
#endif
#endif
