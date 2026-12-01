#include "cvi_buffer.h"
#include "cvi_sys.h"
#include "cvi_vb.h"

#include "cvi_gdc.h"
#include "ldc_uapi.h"
#include "osal.h"
#include "gdc_mesh.h"

#define LDC_YUV_BLACK 0x808000
#define LDC_RGB_BLACK 0x0

#define GDC_SUPPORT_FMT(fmt)                                                   \
	((fmt == PIXEL_FORMAT_NV12) || (fmt == PIXEL_FORMAT_NV21) ||           \
	 (fmt == PIXEL_FORMAT_YUV_400))

#define CHECK_GDC_FORMAT(imgIn, imgOut)                                                                                \
	do {                                                                                                           \
		if (imgIn.stVFrame.enPixelFormat != imgOut.stVFrame.enPixelFormat) {                                   \
			CVI_TRACE_GDC(CVI_DBG_ERR, "in/out pixelformat(%d-%d) mismatch\n",                             \
				      imgIn.stVFrame.enPixelFormat, imgOut.stVFrame.enPixelFormat);                    \
			return CVI_ERR_GDC_ILLEGAL_PARAM;                                                              \
		}                                                                                                      \
		if (!GDC_SUPPORT_FMT(imgIn.stVFrame.enPixelFormat)) {                                                  \
			CVI_TRACE_GDC(CVI_DBG_ERR, "pixelformat(%d) unsupported\n", imgIn.stVFrame.enPixelFormat);     \
			return CVI_ERR_GDC_ILLEGAL_PARAM;                                                              \
		}                                                                                                      \
	} while (0)

#define MOD_CHECK_NULL_PTR(id, ptr) \
	do { \
		if (!(ptr)) { \
			CVI_TRACE_ID(CVI_DBG_ERR, id, #ptr " NULL pointer\n"); \
			return CVI_DEF_ERR(id, EN_ERR_LEVEL_ERROR, EN_ERR_NULL_PTR); \
		} \
	} while (0)

static CVI_S32 gdc_rotation_check_size(ROTATION_E enRotation, const GDC_TASK_ATTR_S *pstTask)
{
	if (enRotation >= ROTATION_MAX) {
		CVI_TRACE_GDC(CVI_DBG_ERR, "invalid rotation(%d).\n", enRotation);
		return CVI_ERR_GDC_ILLEGAL_PARAM;
	}

	if (enRotation == ROTATION_90 || enRotation == ROTATION_270 || enRotation == ROTATION_XY_FLIP) {
		if (pstTask->stImgOut.stVFrame.u32Width < pstTask->stImgIn.stVFrame.u32Height) {
			CVI_TRACE_GDC(CVI_DBG_ERR, "rotation(%d) invalid: 'output width(%d) < input height(%d)'\n",
				      enRotation, pstTask->stImgOut.stVFrame.u32Width,
				      pstTask->stImgIn.stVFrame.u32Height);
			return CVI_ERR_GDC_ILLEGAL_PARAM;
		}
		if (pstTask->stImgOut.stVFrame.u32Height < pstTask->stImgIn.stVFrame.u32Width) {
			CVI_TRACE_GDC(CVI_DBG_ERR, "rotation(%d) invalid: 'output height(%d) < input width(%d)'\n",
				      enRotation, pstTask->stImgOut.stVFrame.u32Height,
				      pstTask->stImgIn.stVFrame.u32Width);
			return CVI_ERR_GDC_ILLEGAL_PARAM;
		}
	} else {
		if (pstTask->stImgOut.stVFrame.u32Width < pstTask->stImgIn.stVFrame.u32Width) {
			CVI_TRACE_GDC(CVI_DBG_ERR, "rotation(%d) invalid: 'output width(%d) < input width(%d)'\n",
				      enRotation, pstTask->stImgOut.stVFrame.u32Width,
				      pstTask->stImgIn.stVFrame.u32Width);
			return CVI_ERR_GDC_ILLEGAL_PARAM;
		}
		if (pstTask->stImgOut.stVFrame.u32Height < pstTask->stImgIn.stVFrame.u32Height) {
			CVI_TRACE_GDC(CVI_DBG_ERR, "rotation(%d) invalid: 'output height(%d) < input height(%d)'\n",
				      enRotation, pstTask->stImgOut.stVFrame.u32Height,
				      pstTask->stImgIn.stVFrame.u32Height);
			return CVI_ERR_GDC_ILLEGAL_PARAM;
		}
	}

	return CVI_SUCCESS;
}

/**************************************************************************
 *   Public APIs.
 **************************************************************************/
CVI_S32 platform_gdc_suspend(void)
{
	return ldc_driver_ioctl(CVI_LDC_SUSPEND, (unsigned long)NULL);
}

CVI_S32 platform_gdc_resume(void)
{
	return ldc_driver_ioctl(CVI_LDC_RESUME, (unsigned long)NULL);
}

CVI_S32 platform_gdc_init(void)
{
	CVI_S32 s32Ret = CVI_SUCCESS;
	// CVI_S32 fd = get_ldc_fd();

	// s32Ret = gdc_init(fd);
	// if (s32Ret != CVI_SUCCESS) {
	// 	CVI_TRACE_GDC(CVI_DBG_ERR, "init fail\n");
	// 	return s32Ret;
	// }

	return s32Ret;
}

CVI_S32 platform_gdc_deinit(void)
{
	CVI_S32 s32Ret = CVI_SUCCESS;
	// CVI_S32 fd = get_ldc_fd();

	// s32Ret = gdc_deinit(fd);
	// if (s32Ret != CVI_SUCCESS) {
	// 	CVI_TRACE_GDC(CVI_DBG_ERR, "deinit fail\n");
	// 	return s32Ret;
	// }

	// gdc_free_all_tsk_mesh();

	return s32Ret;
}

CVI_S32 platform_gdc_beginjob(GDC_HANDLE *phHandle)
{
	MOD_CHECK_NULL_PTR(CVI_ID_GDC, phHandle);

	struct gdc_handle_data cfg;

	memset(&cfg, 0, sizeof(cfg));
	if (ldc_driver_ioctl(CVI_LDC_BEGIN_JOB, (unsigned long)&cfg))
		return CVI_FAILURE;

	*phHandle = cfg.handle;

	return CVI_SUCCESS;
}

CVI_S32 platform_gdc_endjob(GDC_HANDLE hHandle)
{
	struct gdc_handle_data cfg;

	memset(&cfg, 0, sizeof(cfg));
	cfg.handle = hHandle;
	return ldc_driver_ioctl(CVI_LDC_END_JOB, (unsigned long)&cfg);
}

CVI_S32 platform_gdc_canceljob(GDC_HANDLE hHandle)
{
	struct gdc_handle_data cfg;

	memset(&cfg, 0, sizeof(cfg));
	cfg.handle = hHandle;
	return ldc_driver_ioctl(CVI_LDC_CANCEL_JOB, (unsigned long)&cfg);
}

CVI_S32 platform_gdc_addrotationtask(GDC_HANDLE hHandle, const GDC_TASK_ATTR_S *pstTask, ROTATION_E enRotation)
{
	MOD_CHECK_NULL_PTR(CVI_ID_GDC, pstTask);
	CHECK_GDC_FORMAT(pstTask->stImgIn, pstTask->stImgOut);
	UNUSED(hHandle);

	if (gdc_rotation_check_size(enRotation, pstTask) != CVI_SUCCESS) {
		CVI_TRACE_GDC(CVI_DBG_ERR, "gdc_rotation_check_size fail\n");
		return CVI_ERR_GDC_ILLEGAL_PARAM;
	}

	struct gdc_task_attr attr;

	memset(&attr, 0, sizeof(attr));
	attr.handle = hHandle;
	memcpy(&attr.stImgIn, &pstTask->stImgIn, sizeof(attr.stImgIn));
	memcpy(&attr.stImgOut, &pstTask->stImgOut, sizeof(attr.stImgOut));
	//memcpy(attr.au64privateData, pstTask->au64privateData, sizeof(attr.au64privateData));
	//attr.reserved = pstTask->reserved;
	attr.enRotation = enRotation;
	return ldc_driver_ioctl(CVI_LDC_ADD_ROT_TASK, (unsigned long)&attr);
}

CVI_S32 platform_gdc_addldctask(GDC_HANDLE hHandle, const GDC_TASK_ATTR_S *pstTask
	, const LDC_ATTR_S *pstLDCAttr, ROTATION_E enRotation)
{
	MOD_CHECK_NULL_PTR(CVI_ID_GDC, pstTask);
	MOD_CHECK_NULL_PTR(CVI_ID_GDC, pstLDCAttr);
	CHECK_GDC_FORMAT(pstTask->stImgIn, pstTask->stImgOut);
	UNUSED(hHandle);

	if (enRotation != ROTATION_0) {
		if (gdc_rotation_check_size(enRotation, pstTask) != CVI_SUCCESS) {
			CVI_TRACE_GDC(CVI_DBG_ERR, "gdc_rotation_check_size fail\n");
			return CVI_ERR_GDC_ILLEGAL_PARAM;
		}
	}

	struct gdc_task_attr attr;

	memset(&attr, 0, sizeof(attr));
	attr.handle = hHandle;
	memcpy(&attr.stImgIn, &pstTask->stImgIn, sizeof(attr.stImgIn));
	memcpy(&attr.stImgOut, &pstTask->stImgOut, sizeof(attr.stImgOut));
	memcpy(attr.au64privateData, pstTask->au64privateData, sizeof(attr.au64privateData));
	attr.reserved = pstTask->reserved;
	attr.enRotation = enRotation;
	return ldc_driver_ioctl(CVI_LDC_ADD_LDC_TASK, (unsigned long)&attr);
}

CVI_S32 platform_gdc_setjobidentity(GDC_HANDLE hHandle, GDC_IDENTITY_ATTR_S *identity_attr)
{
	struct gdc_identity_attr cfg = {0};

	cfg.handle = hHandle;
	memcpy(&cfg.attr, identity_attr, sizeof(*identity_attr));
	return ldc_driver_ioctl(CVI_LDC_SET_JOB_IDENTITY, (unsigned long)&cfg);
}

CVI_S32 platform_gdc_getchnframe(GDC_IDENTITY_ATTR_S *identity, VIDEO_FRAME_INFO_S *pstFrameInfo, CVI_S32 s32MilliSec)
{
	struct gdc_chn_frm_cfg cfg;
	CVI_S32 s32Ret;

	memset(&cfg, 0, sizeof(cfg));
	memcpy(&cfg.identity.attr, identity, sizeof(*identity));
	cfg.MilliSec = s32MilliSec;

	s32Ret = ldc_driver_ioctl(CVI_LDC_GET_CHN_FRM, (unsigned long)&cfg);
	if (s32Ret == CVI_SUCCESS)
		memcpy(pstFrameInfo, &cfg.VideoFrame, sizeof(*pstFrameInfo));

	return s32Ret;
}

CVI_S32 platform_gdc_getworkjob(GDC_HANDLE *phHandle)
{
	struct gdc_handle_data cfg;
	CVI_S32 s32Ret;

	memset(&cfg, 0, sizeof(cfg));
	s32Ret = ldc_driver_ioctl(CVI_LDC_GET_WORK_JOB, (unsigned long)&cfg);
	if (s32Ret != CVI_SUCCESS) {
		CVI_TRACE_GDC(CVI_DBG_ERR, "gdc get work job fail\n");
		return CVI_FAILURE;
	}

	*phHandle = cfg.handle;

	return CVI_SUCCESS;
}

CVI_S32 platform_gdc_attachvbpool(MMF_CHN_S *pChn, VB_POOL u32VbPool)
{
	struct ldc_vb_pool_cfg cfg;

	memset(&cfg, 0, sizeof(cfg));
	cfg.Chn = *pChn;
	cfg.VbPool = u32VbPool;

	return ldc_driver_ioctl(CVI_LDC_ATTACH_VB_POOL, (unsigned long)&cfg);
}

CVI_S32 platform_gdc_detachvbpool(MMF_CHN_S *pChn)
{
	struct ldc_vb_pool_cfg cfg;

	memset(&cfg, 0, sizeof(cfg));
	cfg.Chn = *pChn;
	cfg.VbPool = -1;

	return ldc_driver_ioctl(CVI_LDC_DETACH_VB_POOL, (unsigned long)&cfg);
}

CVI_S32 platform_gdc_genldcmesh(CVI_U32 u32Width, CVI_U32 u32Height, const LDC_ATTR_S *pstLDCAttr,
		const char *name, CVI_U64 *pu64PhyAddr, CVI_VOID **ppVirAddr)
{
	return gdc_gen_ldcmesh(u32Width, u32Height, pstLDCAttr, name, pu64PhyAddr, ppVirAddr);
}

CVI_S32 platform_gdc_loadldcmesh(CVI_U32 u32Width, CVI_U32 u32Height, const char *fileNname
	, const char *tskName, CVI_U64 *pu64PhyAddr, CVI_VOID **ppVirAddr)
{
	return gdc_load_ldcmesh(u32Width, u32Height, fileNname, tskName, pu64PhyAddr, ppVirAddr);
}

CVI_VOID platform_gdc_freecurtaskmesh(CVI_CHAR *tskName)
{
	gdc_free_cur_tsk_mesh(tskName);
}
CVI_S32 platform_gdc_dumpmesh(MESH_DUMP_ATTR_S *pMeshDumpAttr)
{
	MOD_CHECK_NULL_PTR(CVI_ID_GDC, pMeshDumpAttr);

	CVI_U64 phyMesh;
	CVI_VOID *virMesh;
	CVI_U32 VpssGrp = 0, VpssChn = 0, ViPipe = 0, ViChn = 0;
	SIZE_S in_size, out_size;
	CVI_U32 mesh_1st_size, mesh_2nd_size, mesh_size;
	CVI_U32 u32Width, u32Height;
	FILE *fp;
	MOD_ID_E enModId = pMeshDumpAttr->enModId;
	CVI_CHAR *filePath = pMeshDumpAttr->binFileName;
	CVI_S32 s32Ret;
	struct ldc_internal_chn_attr attr;
	CVI_CHAR mesh_name[128];
	TSK_MESH_ATTR_S tskMeshAttr;
	CVI_U8 idx;

	attr.enModId = enModId;

	switch (enModId) {
	case CVI_ID_VI:
		ViChn = pMeshDumpAttr->viMeshAttr.chn;
		ViPipe = pMeshDumpAttr->viMeshAttr.pipe;

		attr.stViChnAttr.ViPipe = ViPipe;
		attr.stViChnAttr.ViChn = ViChn;

		s32Ret = ldc_driver_ioctl(CVI_LDC_GET_INTER_CHN_ATTR, (unsigned long)&attr);
		if (s32Ret != CVI_SUCCESS) {
			CVI_TRACE_VI(CVI_DBG_ERR, "vi get chn attr ioctl failed. errno 0x%x\n", s32Ret);
			return s32Ret;
		}

		u32Width = attr.stViChnAttr.stSize.u32Width;
		u32Height = attr.stViChnAttr.stSize.u32Height;
		in_size.u32Width = ALIGN(u32Width, DEFAULT_ALIGN);
		in_size.u32Height = ALIGN(u32Height, DEFAULT_ALIGN);
		snprintf(mesh_name, 128, "vi_%d_%d", ViPipe, ViChn);
		break;
	case CVI_ID_VPSS:
		VpssGrp = pMeshDumpAttr->vpssMeshAttr.grp;
		VpssChn = pMeshDumpAttr->vpssMeshAttr.chn;

		attr.stVpssChnAttr.VpssGrp = VpssGrp;
		attr.stVpssChnAttr.VpssChn = VpssChn;

		s32Ret = ldc_driver_ioctl(CVI_LDC_GET_INTER_CHN_ATTR, (unsigned long)&attr);
		if (s32Ret != CVI_SUCCESS) {
			CVI_TRACE_GDC(CVI_DBG_ERR, "Grp(%d) Chn(%d) get chn attr fail\n", VpssGrp, VpssChn);
			return s32Ret;
		}
		u32Width = attr.stVpssChnAttr.stSize.u32Width;
		u32Height = attr.stVpssChnAttr.stSize.u32Height;
		in_size.u32Width = ALIGN(u32Width, DEFAULT_ALIGN);
		in_size.u32Height = ALIGN(u32Height, DEFAULT_ALIGN);
		snprintf(mesh_name, 128, "vpss_%d_%d", VpssGrp, VpssChn);
		break;
	default:
		CVI_TRACE_GDC(CVI_DBG_ERR, "not supported\n");
		return CVI_ERR_GDC_NOT_SUPPORT;
	}

	out_size.u32Width = in_size.u32Width;
	out_size.u32Height = in_size.u32Height;

	mesh_gen_get_size(in_size, out_size, &mesh_1st_size, &mesh_2nd_size);
	mesh_size = mesh_1st_size + mesh_2nd_size;

	strcpy(tskMeshAttr.Name, mesh_name);
	idx = gdc_get_tsk_mesh_by_name(&tskMeshAttr);

	if (idx >= GDC_MAX_TSK_MESH) {
		CVI_TRACE_GDC(CVI_DBG_ERR, "tsk mesh count(%d) is out of range(%d)\n", idx + 1, GDC_MAX_TSK_MESH);
		return CVI_ERR_GDC_ILLEGAL_PARAM;
	}

	phyMesh = tskMeshAttr.paddr;
	virMesh = tskMeshAttr.vaddr;
	CVI_TRACE_GDC(CVI_DBG_DEBUG, "dump mesh size:%d, mesh phy addr:%#"PRIx64", vir addr:%p.\n",
		mesh_size, phyMesh, virMesh);

	fp = fopen(filePath, "wb");
	if (!fp) {
		CVI_TRACE_GDC(CVI_DBG_ERR, "open file:%s failed.\n", filePath);
		return CVI_ERR_GDC_ILLEGAL_PARAM;
	}
	fwrite(virMesh, mesh_size, 1, fp);
	fflush(fp);
	fclose(fp);
	return s32Ret;
}

CVI_S32 platform_gdc_loadmesh(MESH_DUMP_ATTR_S *pMeshDumpAttr, const LDC_ATTR_S *pstLDCAttr)
{
	MOD_CHECK_NULL_PTR(CVI_ID_GDC, pMeshDumpAttr);
	MOD_CHECK_NULL_PTR(CVI_ID_GDC, pstLDCAttr);

	CVI_U64 phyMesh;
	CVI_VOID *virMesh;
	CVI_U32 VpssGrp = 0, VpssChn = 0, ViPipe = 0, ViChn = 0;
	SIZE_S in_size, out_size;
	CVI_U32 mesh_1st_size, mesh_2nd_size, mesh_size;
	CVI_U32 u32Width, u32Height;
	FILE *fp;
	MOD_ID_E enModId = pMeshDumpAttr->enModId;
	CVI_CHAR *filePath = pMeshDumpAttr->binFileName;
	CVI_S32 s32Ret = CVI_SUCCESS;
	struct ldc_internal_chn_attr attr;
	struct ldc_internal_chn_ldc_cfg cfg;
	CVI_CHAR mesh_name[128];

	attr.enModId = enModId;
	cfg.enModId = enModId;

	switch (enModId) {
	case CVI_ID_VI:
		ViChn = pMeshDumpAttr->viMeshAttr.chn;
		ViPipe = pMeshDumpAttr->viMeshAttr.pipe;

		attr.stViChnAttr.ViPipe = ViPipe;
		attr.stViChnAttr.ViChn = ViChn;

		s32Ret = ldc_driver_ioctl(CVI_LDC_GET_INTER_CHN_ATTR, (unsigned long)&attr);
		if (s32Ret != CVI_SUCCESS) {
			CVI_TRACE_VI(CVI_DBG_ERR, "vi get chn attr ioctl failed. errno 0x%x\n", s32Ret);
			return s32Ret;
		}

		u32Width = attr.stViChnAttr.stSize.u32Width;
		u32Height = attr.stViChnAttr.stSize.u32Height;
		in_size.u32Width = ALIGN(u32Width, DEFAULT_ALIGN);
		in_size.u32Height = ALIGN(u32Height, DEFAULT_ALIGN);
		snprintf(mesh_name, 128, "vi_%d_%d", ViPipe, ViChn);
		break;
	case CVI_ID_VPSS:
		VpssGrp = pMeshDumpAttr->vpssMeshAttr.grp;
		VpssChn = pMeshDumpAttr->vpssMeshAttr.chn;

		attr.stVpssChnAttr.VpssGrp = VpssGrp;
		attr.stVpssChnAttr.VpssChn = VpssChn;

		s32Ret = ldc_driver_ioctl(CVI_LDC_GET_INTER_CHN_ATTR, (unsigned long)&attr);
		if (s32Ret != CVI_SUCCESS) {
			CVI_TRACE_GDC(CVI_DBG_ERR, "Grp(%d) Chn(%d) get chn attr fail\n", VpssGrp, VpssChn);
			return s32Ret;
		}
		u32Width = attr.stVpssChnAttr.stSize.u32Width;
		u32Height = attr.stVpssChnAttr.stSize.u32Height;
		in_size.u32Width = ALIGN(u32Width, DEFAULT_ALIGN);
		in_size.u32Height = ALIGN(u32Height, DEFAULT_ALIGN);
		snprintf(mesh_name, 128, "vpss_%d_%d", VpssGrp, VpssChn);
		break;
	default:
		CVI_TRACE_GDC(CVI_DBG_ERR, "not supported\n");
		return CVI_ERR_GDC_NOT_SUPPORT;
	}

	out_size.u32Width = in_size.u32Width;
	out_size.u32Height = in_size.u32Height;

	mesh_gen_get_size(in_size, out_size, &mesh_1st_size, &mesh_2nd_size);
	mesh_size = mesh_1st_size + mesh_2nd_size;

	fp = fopen(filePath, "rb");
	if (!fp) {
		CVI_TRACE_GDC(CVI_DBG_ERR, "open file:%s failed.\n", filePath);
		return CVI_ERR_GDC_ILLEGAL_PARAM;
	}
	fseek(fp, 0, SEEK_END);
	int fileSize = ftell(fp);

	if (mesh_size != (CVI_U32)fileSize) {
		CVI_TRACE_GDC(CVI_DBG_ERR, "loadmesh file:(%s) size is not match.\n", filePath);
		fclose(fp);
		return CVI_FAILURE;
	}
	rewind(fp);

	if (CVI_SYS_IonAlloc_Cached(&phyMesh, &virMesh, mesh_name, mesh_size) != CVI_SUCCESS) {
		CVI_TRACE_GDC(CVI_DBG_ERR, "Can't acquire memory for gdc mesh.\n");
		fclose(fp);
		return CVI_ERR_GDC_NOMEM;
	}

	CVI_TRACE_GDC(CVI_DBG_DEBUG, "load mesh size:%d, mesh phy addr:%#\"PRIx64\", vir addr:%p.\n",
		mesh_size, phyMesh, virMesh);

	fread(virMesh, mesh_size, 1, fp);
	CVI_SYS_IonFlushCache(phyMesh, virMesh, mesh_size);

	gdc_free_cur_tsk_mesh(mesh_name);
	if (gdc_set_tsk_mesh_by_name(mesh_name, phyMesh, virMesh)) {
		CVI_TRACE_GDC(CVI_DBG_ERR, "gdc_set_tsk_mesh_by_name fail.\n");
		fclose(fp);
		return CVI_ERR_GDC_NOMEM;
	}

	switch (enModId) {
	case CVI_ID_VI:
		cfg.stViCfg.ViPipe = ViPipe;
		cfg.stViCfg.ViChn = ViChn;
		cfg.stViCfg.stLDCAttr.bEnable = CVI_TRUE;
		memcpy(&cfg.stViCfg.stLDCAttr.stAttr, pstLDCAttr, sizeof(*pstLDCAttr));
		cfg.stViCfg.meshHandle = phyMesh;

		if (ldc_driver_ioctl(CVI_LDC_SET_CHN_LDC_CFG, (unsigned long)&cfg) != CVI_SUCCESS) {
			CVI_TRACE_GDC(CVI_DBG_ERR, "VI Set Chn(%d) LDC fail\n", ViChn);
			fclose(fp);
			return CVI_FAILURE;
		}
		break;
	case CVI_ID_VPSS:
		cfg.stVpssCfg.VpssGrp = VpssGrp;
		cfg.stVpssCfg.VpssChn = VpssChn;
		cfg.stVpssCfg.stLDCAttr.bEnable = CVI_TRUE;
		memcpy(&cfg.stVpssCfg.stLDCAttr.stAttr, pstLDCAttr, sizeof(*pstLDCAttr));
		cfg.stVpssCfg.meshHandle = phyMesh;

		if (ldc_driver_ioctl(CVI_LDC_SET_CHN_LDC_CFG, (unsigned long)&cfg) != CVI_SUCCESS) {
			CVI_TRACE_GDC(CVI_DBG_ERR, "VPSS Set Chn(%d) LDC fail\n", VpssChn);
			fclose(fp);
			return CVI_FAILURE;
		}
		break;
	default:
		CVI_TRACE_GDC(CVI_DBG_ERR, "not supported\n");
		fclose(fp);
		return CVI_ERR_GDC_NOT_SUPPORT;
	}
	fclose(fp);
	return s32Ret;
}

CVI_S32 platform_gdc_loadmeshwithbuf(MESH_DUMP_ATTR_S *pMeshDumpAttr,
	const LDC_ATTR_S *pstLDCAttr, CVI_VOID *pBuf, CVI_U32 Len)
{
	MOD_CHECK_NULL_PTR(CVI_ID_GDC, pMeshDumpAttr);
	MOD_CHECK_NULL_PTR(CVI_ID_GDC, pstLDCAttr);
	MOD_CHECK_NULL_PTR(CVI_ID_GDC, pBuf);

	CVI_U64 phyMesh;
	CVI_VOID *virMesh;
	CVI_U32 VpssGrp = 0, VpssChn = 0, ViPipe = 0, ViChn = 0;
	SIZE_S in_size, out_size;
	CVI_U32 mesh_1st_size, mesh_2nd_size, mesh_size;
	CVI_U32 u32Width, u32Height;
	MOD_ID_E enModId = pMeshDumpAttr->enModId;
	CVI_S32 s32Ret;
	struct ldc_internal_chn_attr attr;
	struct ldc_internal_chn_ldc_cfg cfg;
	CVI_CHAR mesh_name[128];

	attr.enModId = enModId;
	cfg.enModId = enModId;

	switch (enModId) {
	case CVI_ID_VI:
		ViChn = pMeshDumpAttr->viMeshAttr.chn;
		ViPipe = pMeshDumpAttr->viMeshAttr.pipe;

		attr.stViChnAttr.ViPipe = ViPipe;
		attr.stViChnAttr.ViChn = ViChn;

		s32Ret = ldc_driver_ioctl(CVI_LDC_GET_INTER_CHN_ATTR, (unsigned long)&attr);
		if (s32Ret != CVI_SUCCESS) {
			CVI_TRACE_VI(CVI_DBG_ERR, "vi get chn attr ioctl failed. errno 0x%x\n", s32Ret);
			return s32Ret;
		}

		u32Width = attr.stViChnAttr.stSize.u32Width;
		u32Height = attr.stViChnAttr.stSize.u32Height;
		in_size.u32Width = ALIGN(u32Width, DEFAULT_ALIGN);
		in_size.u32Height = ALIGN(u32Height, DEFAULT_ALIGN);
		snprintf(mesh_name, 128, "vi_%d_%d", ViPipe, ViChn);
		break;
	case CVI_ID_VPSS:
		VpssGrp = pMeshDumpAttr->vpssMeshAttr.grp;
		VpssChn = pMeshDumpAttr->vpssMeshAttr.chn;

		attr.stVpssChnAttr.VpssGrp = VpssGrp;
		attr.stVpssChnAttr.VpssChn = VpssChn;

		s32Ret = ldc_driver_ioctl(CVI_LDC_GET_INTER_CHN_ATTR, (unsigned long)&attr);
		if (s32Ret != CVI_SUCCESS) {
			CVI_TRACE_GDC(CVI_DBG_ERR, "Grp(%d) Chn(%d) get chn attr fail\n", VpssGrp, VpssChn);
			return s32Ret;
		}
		u32Width = attr.stVpssChnAttr.stSize.u32Width;
		u32Height = attr.stVpssChnAttr.stSize.u32Height;
		in_size.u32Width = ALIGN(u32Width, DEFAULT_ALIGN);
		in_size.u32Height = ALIGN(u32Height, DEFAULT_ALIGN);
		snprintf(mesh_name, 128, "vpss_%d_%d", VpssGrp, VpssChn);
		break;
	default:
		CVI_TRACE_GDC(CVI_DBG_ERR, "not supported\n");
		return CVI_ERR_GDC_NOT_SUPPORT;
	}

	out_size.u32Width = in_size.u32Width;
	out_size.u32Height = in_size.u32Height;

	mesh_gen_get_size(in_size, out_size, &mesh_1st_size, &mesh_2nd_size);
	mesh_size = mesh_1st_size + mesh_2nd_size;

	if (mesh_size != Len) {
		CVI_TRACE_GDC(CVI_DBG_ERR, "invalid param, Len[%d] not match with MOD[%d] meshsize[%d]\n", Len, enModId, mesh_size);
		return CVI_FAILURE;
	}

	if (CVI_SYS_IonAlloc_Cached(&phyMesh, &virMesh, mesh_name, mesh_size) != CVI_SUCCESS) {
		CVI_TRACE_GDC(CVI_DBG_ERR, "Can't acquire memory for gdc mesh.\n");
		return CVI_ERR_GDC_NOMEM;
	}

	memcpy(virMesh, pBuf, Len);
	CVI_SYS_IonFlushCache(phyMesh, virMesh, mesh_size);

	gdc_free_cur_tsk_mesh(mesh_name);
	if (gdc_set_tsk_mesh_by_name(mesh_name, phyMesh, virMesh)) {
		CVI_TRACE_GDC(CVI_DBG_ERR, "gdc_set_tsk_mesh_by_name fail.\n");
		return CVI_ERR_GDC_NOMEM;
	}

	switch (enModId) {
	case CVI_ID_VI:
		cfg.stViCfg.ViPipe = ViPipe;
		cfg.stViCfg.ViChn = ViChn;
		cfg.stViCfg.stLDCAttr.bEnable = CVI_TRUE;
		memcpy(&cfg.stViCfg.stLDCAttr.stAttr, pstLDCAttr, sizeof(*pstLDCAttr));
		cfg.stViCfg.meshHandle = phyMesh;

		if (ldc_driver_ioctl(CVI_LDC_SET_CHN_LDC_CFG, (unsigned long)&cfg) != CVI_SUCCESS) {
			CVI_TRACE_GDC(CVI_DBG_ERR, "VI Set Chn(%d) LDC fail\n", ViChn);
			return CVI_FAILURE;
		}
		break;
	case CVI_ID_VPSS:
		cfg.stVpssCfg.VpssGrp = VpssGrp;
		cfg.stVpssCfg.VpssChn = VpssChn;
		cfg.stVpssCfg.stLDCAttr.bEnable = CVI_TRUE;
		memcpy(&cfg.stVpssCfg.stLDCAttr.stAttr, pstLDCAttr, sizeof(*pstLDCAttr));
		cfg.stVpssCfg.meshHandle = phyMesh;

		if (ldc_driver_ioctl(CVI_LDC_SET_CHN_LDC_CFG, (unsigned long)&cfg) != CVI_SUCCESS) {
			CVI_TRACE_GDC(CVI_DBG_ERR, "VPSS Set Chn(%d) LDC fail\n", VpssChn);
			return CVI_FAILURE;
		}
		break;
	default:
		CVI_TRACE_GDC(CVI_DBG_ERR, "not supported\n");
		return CVI_ERR_GDC_NOT_SUPPORT;
	}
	return s32Ret;
}
