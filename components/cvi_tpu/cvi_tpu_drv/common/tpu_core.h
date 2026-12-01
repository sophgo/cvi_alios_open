/*
 * Copyright (C) Cvitek Co., Ltd. 2019-2021. All rights reserved.
 *
 * File Name: tpu_core.h
 * Description: tpu driver core data model shared by common and hal
 */

#ifndef __TPU_CORE_H__
#define __TPU_CORE_H__
#ifdef __cplusplus
extern "C" {
#endif

#include <debug/dbg.h>
#include "aos/cli.h"
#include "rtos_types.h"
#include "semaphore.h"
#include "drv/list.h"
#include "pthread.h"

struct cvi_kernel_work {
	pthread_t work_thread;
	sem_t task_wait_sem;
	sem_t done_wait_sem;
	dlist_t task_list;
	pthread_mutex_t task_list_lock;
	dlist_t done_list;
	pthread_mutex_t done_list_lock;
	int work_run;
};

struct cvi_tpu_device {
	sem_t tdma_done;
	uintptr_t tdma_paddr;
	uintptr_t tiu_paddr;
	int tdma_irq;
	pthread_mutex_t dev_lock;
	pthread_mutex_t  close_lock;
	int use_count;
	int running_count;
	int suspend_count;
	int resume_count;
	void *private_data;
	struct cvi_kernel_work kernel_work;
	int tdma_irq_num;
};

/* hardware resources exported by the chip hal */
struct tpu_hw_info {
	uintptr_t tdma_base;
	uintptr_t tiu_base;
	int tdma_irq;
};

struct tpu_tdma_pio_info {
	uint64_t paddr_src;
	uint64_t paddr_dst;
	uint32_t h;
	uint32_t w_bytes;
	uint32_t stride_bytes_src;
	uint32_t stride_bytes_dst;
	uint32_t enable_2d;
	uint32_t leng_bytes;
};

struct tpu_tee_submit_info {
	//tee
	uint64_t dmabuf_paddr;
	uint64_t gaddr_base2;
	uint64_t gaddr_base3;
	uint64_t gaddr_base4;
	uint64_t gaddr_base5;
	uint64_t gaddr_base6;
	uint64_t gaddr_base7;
};

enum tpu_msg_prio {
	TPU_ERR 	= 0x0001,
	TPU_WARN	= 0x0002,
	TPU_INFO	= 0x0004,
	TPU_DBG 	= 0x0008,
	TPU_VB2 	= 0x0010,
	TPU_ISP_IRQ = 0x0020,
};

#ifndef TPU_PRINTK_LEVEL
#define TPU_PRINTK_LEVEL 2
#endif

#define tpu_printf(level, fmt, arg...) \
		do { \
			if (level <= TPU_PRINTK_LEVEL) \
				aos_debug_printf("[%s():%d] " fmt, __FUNCTION__, __LINE__, ## arg); \
		} while (0)

#ifdef __cplusplus
}
#endif
#endif
