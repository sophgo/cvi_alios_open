#ifndef __MW_CV190X_VI_ISP_COMPAT_H__
#define __MW_CV190X_VI_ISP_COMPAT_H__

#include "../include/vi_snsr.h"
#include "../../../cvi_osdrv/include/chip/cv190x/uapi/isp/vi_isp.h"

/* Mars3-derived ISP sources use the legacy enum tag. */
#define ISP_SCENE_INFO isp_scene_info

struct isp_proc_cfg {
	void *buffer;
#ifdef __arm__
	__u32 padding;
#endif
	size_t buffer_size;
};

#endif /* __MW_CV190X_VI_ISP_COMPAT_H__ */
