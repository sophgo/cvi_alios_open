#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <aos/cli.h>
#include "sys/prctl.h"
#include "media_video.h"
#include "rtos_types.h"
#include "cvi_common.h"
#include "cvi_comm_sys.h"
#include "cvi_comm_vi.h"
#include "common_vi.h"
#include "cvi_type.h"
#include "cvi_param.h"
#include "cvi_vb.h"
#include "cvi_sys.h"
#include "cvi_vi.h"
#include "cvi_vpss.h"
#include "cvi_isp.h"
#include "cvi_buffer.h"
#include "cvi_math.h"

#include "base_uapi.h"
#include "sys_uapi.h"
#include "vi_uapi.h"
#include "rgn_uapi.h"
#include "ldc_uapi.h"
#include "vpss_uapi.h"
#include "cvi_mipi.h"

#if (CONFIG_SUPPORT_TEST_IVE == 1)
#include "cvi_ive_interface.h"
#endif

#include "cvi_vo.h"
#include "cvi_venc.h"
#include "cvi_region.h"

#include "cvi_ae_comm.h"

extern int base_driver_init(void);
extern void base_driver_exit(void);
extern int sys_driver_init(void);
extern void sys_driver_exit(void);
extern int snsr_i2c_driver_init(void);
extern void snsr_i2c_driver_exit(void);
extern int vi_driver_init(void);
extern void vi_driver_exit(void);
extern int vpss_driver_init(void);
extern void vpss_driver_exit(void);
extern int rgn_driver_init(void);
extern void rgn_driver_exit(void);
extern int ldc_driver_init(void);
extern void ldc_driver_exit(void);
#include "cvi_awb_comm.h"
#include "cvi_awb.h"
#include "cvi_ae.h"
#include "cvi_bin.h"
#include "app_ai.h"
#include "cvi_phobos3_compat.h"
#include "cvi_sys.h"
#include "gui_display.h"

#include <yoc/partition.h>
#include "cvi_gdc.h"
#include "vfs.h"

#if CONFIG_APP_DUMP_FRAME
#include <drv/tick.h>

#ifndef CONFIG_PARTITION_SUPPORT_SD
#define CONFIG_PARTITION_SUPPORT_SD 0
#endif

#ifndef CONFIG_COMP_SDMMC
#define CONFIG_COMP_SDMMC 0
#endif

#if defined(AOS_COMP_VFS) && AOS_COMP_VFS && defined(AOS_COMP_FATFS) && AOS_COMP_FATFS && \
	CONFIG_PARTITION_SUPPORT_SD && CONFIG_COMP_SDMMC
#define MEDIA_DUMP_SD_ENABLED 1
#include "fatfs_vfs.h"
#include "vfs.h"
#else
#define MEDIA_DUMP_SD_ENABLED 0
#endif
#endif

#if CONFIG_APP_VENC_SUPPORT
static PARAM_VENC_CFG_S *g_pstVencCfg = NULL;

struct venc_stream_dump_ctx {
	pthread_t thread;
	VENC_CHN chn;
	volatile int stop;
	int started;
};

static struct venc_stream_dump_ctx g_vencStreamDump[VENC_MAX_CHN_NUM];
static void _MEDIA_VIDEO_StartVencStreamDump(PARAM_VENC_CFG_S *cfg);
static void _MEDIA_VIDEO_StopVencStreamDump(void);
#endif

static int g_mediaVideoRunStatus = 0;
static int _MEDIA_VIDEO_SysVbInit(void);
static ISP_SENSOR_EXP_FUNC_S g_stSnsrSensorFunc[VI_MAX_DEV_NUM];

static int start_isp(ISP_PUB_ATTR_S stPubAttr, VI_PIPE ViPipe)
{
	//Param init
	CVI_S32 s32Ret;
	ISP_STATISTICS_CFG_S stsCfg = {0};
	CVI_ISP_GetStatisticsConfig(0, &stsCfg);
	stsCfg.stAECfg.stCrop[0].bEnable = 0;
	stsCfg.stAECfg.stCrop[0].u16X = stsCfg.stAECfg.stCrop[0].u16Y = 0;
	stsCfg.stAECfg.stCrop[0].u16W = stPubAttr.stWndRect.u32Width;
	stsCfg.stAECfg.stCrop[0].u16H = stPubAttr.stWndRect.u32Height;
	memset(stsCfg.stAECfg.au8Weight, 1, AE_WEIGHT_ZONE_ROW * AE_WEIGHT_ZONE_COLUMN * sizeof(CVI_U8));
	stsCfg.stWBCfg.u16ZoneRow = AWB_ZONE_ORIG_ROW;
	stsCfg.stWBCfg.u16ZoneCol = AWB_ZONE_ORIG_COLUMN;
	stsCfg.stWBCfg.stCrop.bEnable = 0;
	stsCfg.stWBCfg.stCrop.u16X = stsCfg.stWBCfg.stCrop.u16Y = 0;
	stsCfg.stWBCfg.stCrop.u16W = stPubAttr.stWndRect.u32Width;
	stsCfg.stWBCfg.stCrop.u16H = stPubAttr.stWndRect.u32Height;
	stsCfg.stWBCfg.u16BlackLevel = 0;
	stsCfg.stWBCfg.u16WhiteLevel = 4095;
	stsCfg.stFocusCfg.stConfig.bEnable = 1;
	stsCfg.stFocusCfg.stConfig.u8HFltShift = 1;
	stsCfg.stFocusCfg.stConfig.s8HVFltLpCoeff[0] = 1;
	stsCfg.stFocusCfg.stConfig.s8HVFltLpCoeff[1] = 2;
	stsCfg.stFocusCfg.stConfig.s8HVFltLpCoeff[2] = 3;
	stsCfg.stFocusCfg.stConfig.s8HVFltLpCoeff[3] = 5;
	stsCfg.stFocusCfg.stConfig.s8HVFltLpCoeff[4] = 10;
	stsCfg.stFocusCfg.stConfig.stRawCfg.PreGammaEn = 0;
	stsCfg.stFocusCfg.stConfig.stPreFltCfg.PreFltEn = 1;
	stsCfg.stFocusCfg.stConfig.u16Hwnd = 17;
	stsCfg.stFocusCfg.stConfig.u16Vwnd = 15;
	stsCfg.stFocusCfg.stConfig.stCrop.bEnable = 0;
	// AF offset and size has some limitation.
	stsCfg.stFocusCfg.stConfig.stCrop.u16X = AF_XOFFSET_MIN;
	stsCfg.stFocusCfg.stConfig.stCrop.u16Y = AF_YOFFSET_MIN;
	stsCfg.stFocusCfg.stConfig.stCrop.u16W = stPubAttr.stWndRect.u32Width - AF_XOFFSET_MIN * 2;
	stsCfg.stFocusCfg.stConfig.stCrop.u16H = stPubAttr.stWndRect.u32Height - AF_YOFFSET_MIN * 2;
	//Horizontal HP0
	stsCfg.stFocusCfg.stHParam_FIR0.s8HFltHpCoeff[0] = 0;
	stsCfg.stFocusCfg.stHParam_FIR0.s8HFltHpCoeff[1] = 0;
	stsCfg.stFocusCfg.stHParam_FIR0.s8HFltHpCoeff[2] = 13;
	stsCfg.stFocusCfg.stHParam_FIR0.s8HFltHpCoeff[3] = 24;
	stsCfg.stFocusCfg.stHParam_FIR0.s8HFltHpCoeff[4] = 0;
	//Horizontal HP1
	stsCfg.stFocusCfg.stHParam_FIR1.s8HFltHpCoeff[0] = 1;
	stsCfg.stFocusCfg.stHParam_FIR1.s8HFltHpCoeff[1] = 2;
	stsCfg.stFocusCfg.stHParam_FIR1.s8HFltHpCoeff[2] = 4;
	stsCfg.stFocusCfg.stHParam_FIR1.s8HFltHpCoeff[3] = 8;
	stsCfg.stFocusCfg.stHParam_FIR1.s8HFltHpCoeff[4] = 0;
	//Vertical HP
	stsCfg.stFocusCfg.stVParam_FIR.s8VFltHpCoeff[0] = 13;
	stsCfg.stFocusCfg.stVParam_FIR.s8VFltHpCoeff[1] = 24;
	stsCfg.stFocusCfg.stVParam_FIR.s8VFltHpCoeff[2] = 0;
	stsCfg.unKey.bit1FEAeGloStat = stsCfg.unKey.bit1FEAeLocStat =
	stsCfg.unKey.bit1AwbStat1 = stsCfg.unKey.bit1AwbStat2 = stsCfg.unKey.bit1FEAfStat = 1;
	//LDG
	stsCfg.stFocusCfg.stConfig.u8ThLow = 0;
	stsCfg.stFocusCfg.stConfig.u8ThHigh = 255;
	stsCfg.stFocusCfg.stConfig.u8GainLow = 30;
	stsCfg.stFocusCfg.stConfig.u8GainHigh = 20;
	stsCfg.stFocusCfg.stConfig.u8SlopLow = 8;
	stsCfg.stFocusCfg.stConfig.u8SlopHigh = 15;
	//Register callback & call API
	ALG_LIB_S stAeLib, stAwbLib;
	stAeLib.s32Id = stAwbLib.s32Id = ViPipe;
	ISP_BIND_ATTR_S stBindAttr;
	stBindAttr.stAeLib.s32Id = stBindAttr.stAwbLib.s32Id = ViPipe;

	strncpy(stAeLib.acLibName, CVI_AE_LIB_NAME, ALG_LIB_NAME_SIZE_MAX);
	strncpy(stAwbLib.acLibName, CVI_AWB_LIB_NAME, ALG_LIB_NAME_SIZE_MAX);
	strncpy(stBindAttr.stAeLib.acLibName, CVI_AE_LIB_NAME, ALG_LIB_NAME_SIZE_MAX);
	strncpy(stBindAttr.stAwbLib.acLibName, CVI_AWB_LIB_NAME, ALG_LIB_NAME_SIZE_MAX);
	s32Ret = CVI_AE_Register(ViPipe, &stAeLib);
	if (s32Ret != CVI_SUCCESS) {
		MEDIABUG_PRINTF("AE Algo register failed!, error: %d\n",	s32Ret);
		return s32Ret;
	}
	s32Ret = CVI_AWB_Register(ViPipe, &stAwbLib);
	if (s32Ret != CVI_SUCCESS) {
		MEDIABUG_PRINTF("AWB Algo register failed!, error: %d\n", s32Ret);
		return s32Ret;
	}
	s32Ret = CVI_ISP_SetBindAttr(ViPipe, &stBindAttr);
	if (s32Ret != CVI_SUCCESS) {
		MEDIABUG_PRINTF("Bind Algo failed with %d!\n", s32Ret);
	}
	s32Ret = CVI_ISP_MemInit(ViPipe);
	if (s32Ret != CVI_SUCCESS) {
		MEDIABUG_PRINTF("Init Ext memory failed with %#x!\n", s32Ret);
		return s32Ret;
	}
	s32Ret = CVI_ISP_SetPubAttr(ViPipe, &stPubAttr);
	if (s32Ret != CVI_SUCCESS) {
		MEDIABUG_PRINTF("SetPubAttr failed with %#x!\n", s32Ret);
		return s32Ret;
	}
	s32Ret = CVI_ISP_SetStatisticsConfig(ViPipe, &stsCfg);
	if (s32Ret != CVI_SUCCESS) {
		MEDIABUG_PRINTF("ISP Set Statistic failed with %#x!\n", s32Ret);
		return s32Ret;
	}

#if(CONFIG_APP_ISP_BYPASS == 0)
    CVI_ISP_SetBypassFrm(0, 0);
#endif

	s32Ret = CVI_ISP_Init(ViPipe);
	if (s32Ret != CVI_SUCCESS) {
		MEDIABUG_PRINTF("ISP Init failed with %#x!\n", s32Ret);
		return s32Ret;
	}

#if !CONFIG_MEDIA_DISABLE_ISP_ULOG_THREADS
	/* cv190x AliOS ISP MW creates and detaches the ISP%d_RUN thread here. */
	s32Ret = CVI_ISP_Run(ViPipe);
	if (s32Ret != CVI_SUCCESS) {
		MEDIABUG_PRINTF("ISP Run failed with %#x!\n", s32Ret);
		return s32Ret;
	} else {
		MEDIABUG_PRINTF("ISP%d Run ok!\n", ViPipe);
	}
#endif

	return CVI_SUCCESS;
}

static int stop_isp(VI_PIPE ViPipe)
{
    //Param init
    CVI_S32 s32Ret;
    ALG_LIB_S stAeLib, stAwbLib;
    stAeLib.s32Id = stAwbLib.s32Id = ViPipe;
    strncpy(stAeLib.acLibName, CVI_AE_LIB_NAME, ALG_LIB_NAME_SIZE_MAX);
    strncpy(stAwbLib.acLibName, CVI_AWB_LIB_NAME, ALG_LIB_NAME_SIZE_MAX);
    //Stop ISP
    s32Ret = CVI_ISP_Exit(ViPipe);
    if (s32Ret != CVI_SUCCESS) {
        MEDIABUG_PRINTF("ISP Exit failed with %#x!\n", s32Ret);
        return s32Ret;
    }


    CVI_S32 snsr_type[VI_MAX_DEV_NUM];
    ISP_SNS_OBJ_S* pSnsObj;
    CVI_U8 dev_num;
    MEDIA_CHECK_RET(getSnsType(snsr_type, &dev_num), "getSnsType fail");
    pSnsObj = getSnsObj(snsr_type[ViPipe]);
    MEDIA_CHECK_RET(pSnsObj->pfnUnRegisterCallback(ViPipe, &stAeLib, &stAwbLib),
                    "sensor_unregister_callback failed");

    s32Ret = CVI_AE_UnRegister(ViPipe, &stAeLib);
    if (s32Ret) {
        MEDIABUG_PRINTF("AE Algo unRegister failed!, error: %d\n", s32Ret);
        return s32Ret;
    }
    s32Ret = CVI_AWB_UnRegister(ViPipe, &stAwbLib);
    if (s32Ret) {
        MEDIABUG_PRINTF("AWB Algo unRegister failed!, error: %d\n", s32Ret);
        return s32Ret;
    }
    MEDIABUG_PRINTF("******stop isp******\n");

    return CVI_SUCCESS;
}


static int _media_sensor_drv_init(PARAM_VI_CFG_S *pstViCtx)
{
    //Sensor
    CVI_S32 snsr_type[VI_MAX_DEV_NUM];
    ISP_SNS_OBJ_S *pSnsObj[VI_MAX_DEV_NUM] = {0};
    ISP_CMOS_SENSOR_IMAGE_MODE_S stSnsrMode[VI_MAX_DEV_NUM];
    CVI_U8 dev_num;
    ISP_SNS_COMMBUS_U unSnsrBusInfo = {0};
    RX_INIT_ATTR_S stRxInitAttr;
    ISP_INIT_ATTR_S InitAttr = {0};
    ALG_LIB_S stAeLib = {0};
    ALG_LIB_S stAwbLib = {0};
    CVI_S32 s32Ret;
    if(pstViCtx == NULL) {
        MEDIABUG_PRINTF("%s pstViCtx NULL err \n",__func__);
        return CVI_FAILURE;
    }
    MEDIA_CHECK_RET(getSnsType(snsr_type, &dev_num), "getSnsType fail");
    for (CVI_U8 i = 0; i < dev_num; i++) {
        pSnsObj[i] = getSnsObj(snsr_type[i]);
        MEDIA_CHECK_RET(getSnsMode(i, &stSnsrMode[i]), "stSnsrMode fail");
    }
    /* clock enable */
    // vip_clk_en();
    /************************************************
     * start sensor
     ************************************************/
    InitAttr.enGainMode = SNS_GAIN_MODE_SHARE;

    for (CVI_U8 i = 0; i < dev_num; ++i) {
        if (!pSnsObj[i]) {
            MEDIABUG_PRINTF("sns obj[%d] is null.\n", i);
            return CVI_FAILURE;
        }
        pstViCtx->pstSensorCfg[i].pSnsObj = pSnsObj[i];

        memset(&stRxInitAttr, 0, sizeof(stRxInitAttr));
        stRxInitAttr.MipiDev = i;
        stRxInitAttr.MipiMode = 0xff;
        memcpy(stRxInitAttr.as16LaneId,
               pstViCtx->pstSensorCfg[i].as16LaneId,
               sizeof(stRxInitAttr.as16LaneId));
        memcpy(stRxInitAttr.as8PNSwap,
               pstViCtx->pstSensorCfg[i].as8PNSwap,
               sizeof(stRxInitAttr.as8PNSwap));
        stRxInitAttr.stMclkAttr.bMclkEn = CVI_TRUE;
        stRxInitAttr.stMclkAttr.u8Mclk = pstViCtx->pstSensorCfg[i].u8MclkCam;

        if (pSnsObj[i]->pfnPatchRxAttr) {
            s32Ret = pSnsObj[i]->pfnPatchRxAttr(i, &stRxInitAttr);
            if (s32Ret != CVI_SUCCESS) {
                MEDIABUG_PRINTF("sensor patch rx attr failed!\n");
                return CVI_FAILURE;
            }
        }

        unSnsrBusInfo.s8I2cDev = pstViCtx->pstSensorCfg[i].s8I2cDev;
        InitAttr.u16UseHwSync = pstViCtx->pstSensorCfg[i].bHwSync;
        if(pstViCtx->pstSensorCfg[i].s32I2cAddr != -1) {
            if(pSnsObj[i]->pfnPatchI2cAddr != NULL)
                pSnsObj[i]->pfnPatchI2cAddr(i, pstViCtx->pstSensorCfg[i].s32I2cAddr);
        }
        pSnsObj[i]->pfnSetInit(i, &InitAttr);
        pSnsObj[i]->pfnSetBusInfo(i, unSnsrBusInfo);

        stAeLib.s32Id = stAwbLib.s32Id = i;
        strncpy(stAeLib.acLibName, CVI_AE_LIB_NAME, sizeof(stAeLib.acLibName));
        strncpy(stAwbLib.acLibName, CVI_AWB_LIB_NAME, sizeof(stAwbLib.acLibName));
        pSnsObj[i]->pfnRegisterCallback(i, &stAeLib, &stAwbLib);
        pSnsObj[i]->pfnExpSensorCb(&g_stSnsrSensorFunc[i]);

        stSnsrMode[i].f32Fps = pstViCtx->pstSensorCfg[i].s32Framerate ?
                               pstViCtx->pstSensorCfg[i].s32Framerate : 30;
        stSnsrMode[i].u8LaneNum = 2;
        s32Ret = g_stSnsrSensorFunc[i].pfn_cmos_set_image_mode(i, &stSnsrMode[i]);
        if (s32Ret != CVI_SUCCESS) {
            MEDIABUG_PRINTF("sensor set image mode failed!\n");
            return CVI_FAILURE;
        }
        s32Ret = g_stSnsrSensorFunc[i].pfn_cmos_set_wdr_mode(i, stSnsrMode[i].u8SnsMode);
        if (s32Ret != CVI_SUCCESS) {
            MEDIABUG_PRINTF("sensor set wdr mode failed!\n");
            return CVI_FAILURE;
        }
    }

    return CVI_SUCCESS;
}

static int _media_sensor_mipi_init(PARAM_VI_CFG_S *pstViCtx, CVI_U8 devNum)
{
    SNS_COMBO_DEV_ATTR_S devAttr = {0};
    VI_DEV ViDev;
    ISP_SNS_OBJ_S *pSnsObj[VI_MAX_DEV_NUM] = {0};
    RX_INIT_ATTR_S stRxInitAttr;
    CVI_S32 s32Ret;

    if (pstViCtx == NULL) {
        MEDIABUG_PRINTF("%s pstViCtx NULL err \n", __func__);
        return CVI_FAILURE;
    }

    for (CVI_U8 i = 0; i < devNum; ++i) {
        pSnsObj[i] = pstViCtx->pstSensorCfg[i].pSnsObj;
        if (!pSnsObj[i]) {
            MEDIABUG_PRINTF("sns obj[%d] is null.\n", i);
            return CVI_FAILURE;
        }

        ViDev = pstViCtx->pstDevInfo[i].u8AttachDev > 0 ?
                VI_MAX_PHY_DEV_NUM + pstViCtx->pstDevInfo[i].u8AttachDev - 1 : i;

        memset(&stRxInitAttr, 0, sizeof(stRxInitAttr));
        stRxInitAttr.MipiDev = i;
        stRxInitAttr.MipiMode = 0xff;
        memcpy(stRxInitAttr.as16LaneId,
               pstViCtx->pstSensorCfg[i].as16LaneId,
               sizeof(stRxInitAttr.as16LaneId));
        memcpy(stRxInitAttr.as8PNSwap,
               pstViCtx->pstSensorCfg[i].as8PNSwap,
               sizeof(stRxInitAttr.as8PNSwap));
        stRxInitAttr.stMclkAttr.bMclkEn = CVI_TRUE;
        stRxInitAttr.stMclkAttr.u8Mclk = pstViCtx->pstSensorCfg[i].u8MclkCam;

        if(pstViCtx->pstSensorCfg[i].u8DisableRst != CVI_TRUE) {
        #if (!CONFIG_SENSOR_QUICK_STARTUP)
            CVI_MIPI_SetSensorReset(i,
                    pstViCtx->pstSensorCfg[i].u32Rst_port_idx,
                    pstViCtx->pstSensorCfg[i].u32Rst_pin,
                    pstViCtx->pstSensorCfg[i].u32Rst_pol, 1);
        #endif
        }

        /*virtual dev do not config cif again*/
        if (ViDev >= VI_MAX_PHY_DEV_NUM) {
            continue;
        }

        CVI_MIPI_SetMipiReset(i, 1);
        s32Ret = pSnsObj[i]->pfnGetRxAttr(i, &devAttr);
        if (s32Ret != CVI_SUCCESS) {
            MEDIABUG_PRINTF("sensor get rx attr failed!\n");
            return CVI_FAILURE;
        }
        if (devAttr.input_mode == INPUT_MODE_MIPI) {
            devAttr.mipi_attr.dphy.enable = stRxInitAttr.hsettlen;
            devAttr.mipi_attr.dphy.hs_settle = stRxInitAttr.hsettle;
        }
        if (devAttr.input_mode == INPUT_MODE_MIPI ||
            devAttr.input_mode == INPUT_MODE_SUBLVDS ||
            devAttr.input_mode == INPUT_MODE_HISPI) {
            devAttr.cif_mode = stRxInitAttr.MipiMode;
        }
        if(pstViCtx->pstSensorCfg[i].bSetDevAttr != 0) {
            devAttr.devno = i;
            devAttr.mac_clk = pstViCtx->pstSensorCfg[i].s16MacClk;
            devAttr.mclk.cam = pstViCtx->pstSensorCfg[i].u8MclkCam;
            devAttr.mclk.freq = pstViCtx->pstSensorCfg[i].u8MclkFreq;
        }
        s32Ret = CVI_MIPI_SetMipiAttr(i, &devAttr);
        if (s32Ret != CVI_SUCCESS) {
            MEDIABUG_PRINTF("set mipi attr failed!\n");
            return CVI_FAILURE;
        }
    }
    for (CVI_U8 i = 0; i < devNum; ++i) {
        ViDev = pstViCtx->pstDevInfo[i].u8AttachDev > 0 ?
                VI_MAX_PHY_DEV_NUM + pstViCtx->pstDevInfo[i].u8AttachDev - 1 : i;
            if(pstViCtx->pstSensorCfg[i].u8DisableRst != CVI_TRUE) {
                if (ViDev < VI_MAX_PHY_DEV_NUM) {
                    pSnsObj[i]->pfnGetRxAttr(i, &devAttr);
                    CVI_MIPI_SetSensorClock(i, 1);
                    usleep(200 * 1000);
                }
            #if (!CONFIG_SENSOR_QUICK_STARTUP)
                CVI_MIPI_SetSensorReset(i,
                        pstViCtx->pstSensorCfg[i].u32Rst_port_idx,
                        pstViCtx->pstSensorCfg[i].u32Rst_pin,
                        pstViCtx->pstSensorCfg[i].u32Rst_pol, 0);
                usleep(200 * 1000);
            #endif
        }

        if (pSnsObj[i]->pfnSnsProbe
            ) {
            s32Ret = pSnsObj[i]->pfnSnsProbe(ViDev);
            if (s32Ret) {
                MEDIABUG_PRINTF("sensor probe failed!\n");
                return CVI_FAILURE;
            }
        }
    }
    return CVI_SUCCESS;
}

//设置开机快速收敛参数 5 个节点，Luma 和Bv 一一对应
static int setFastConvergeAttr(VI_PIPE ViPipe, CVI_BOOL en)
{
    if (ViPipe == 0) {
        CVI_S16 firstFrLuma[5] = {357, 368, 417, 499, 557};
        CVI_S16 targetBv[5] = {373, 382, 423, 450, 500};
        ISP_AE_BOOT_FAST_CONVERGE_S stConvergeAttr;

        stConvergeAttr.bEnable = en;
        stConvergeAttr.availableNode = 5;
        memcpy(stConvergeAttr.firstFrLuma, firstFrLuma,sizeof(firstFrLuma));
        memcpy(stConvergeAttr.targetBv, targetBv, sizeof(targetBv));
        CVI_ISP_SetFastConvergeAttr(ViPipe, &stConvergeAttr);
    } else {
        CVI_S16 firstFrLuma[5] = {356, 433, 480, 499, 751};
        CVI_S16 targetBv[5] = {270, 305, 344, 360, 433};
        ISP_AE_BOOT_FAST_CONVERGE_S stConvergeAttr;

        stConvergeAttr.bEnable = en;
        stConvergeAttr.availableNode = 5;
        memcpy(stConvergeAttr.firstFrLuma, firstFrLuma,sizeof(firstFrLuma));
        memcpy(stConvergeAttr.targetBv, targetBv, sizeof(targetBv));
        CVI_ISP_SetFastConvergeAttr(ViPipe, &stConvergeAttr);
    }
    return CVI_SUCCESS;
}


#if CONFIG_APP_DUMP_FRAME
static void getFmtName(PIXEL_FORMAT_E enPixFmt, CVI_CHAR *szName, CVI_U32 u32Size)
{
	switch (enPixFmt) {
	case PIXEL_FORMAT_RGB_BAYER_8BPP:
		snprintf(szName, u32Size, "bayer8");
		break;
	case PIXEL_FORMAT_RGB_BAYER_10BPP:
		snprintf(szName, u32Size, "bayer10");
		break;
	case PIXEL_FORMAT_RGB_BAYER_12BPP:
		snprintf(szName, u32Size, "bayer12");
		break;
	case PIXEL_FORMAT_RGB_BAYER_14BPP:
		snprintf(szName, u32Size, "bayer14");
		break;
	case PIXEL_FORMAT_RGB_BAYER_16BPP:
		snprintf(szName, u32Size, "bayer16");
		break;
	case PIXEL_FORMAT_RGB_888:
		snprintf(szName, u32Size, "rgb");
		break;
	case PIXEL_FORMAT_BGR_888:
		snprintf(szName, u32Size, "bgr");
		break;
	case PIXEL_FORMAT_RGB_888_PLANAR:
		snprintf(szName, u32Size, "rgbm");
		break;
	case PIXEL_FORMAT_BGR_888_PLANAR:
		snprintf(szName, u32Size, "bgrm");
		break;
	case PIXEL_FORMAT_YUV_PLANAR_422:
		snprintf(szName, u32Size, "p422");
		break;
	case PIXEL_FORMAT_YUV_PLANAR_420:
		snprintf(szName, u32Size, "p420");
		break;
	case PIXEL_FORMAT_YUV_PLANAR_444:
		snprintf(szName, u32Size, "p444");
		break;
	case PIXEL_FORMAT_YUV_400:
		snprintf(szName, u32Size, "y");
		break;
	case PIXEL_FORMAT_HSV_888:
		snprintf(szName, u32Size, "hsv");
		break;
	case PIXEL_FORMAT_HSV_888_PLANAR:
		snprintf(szName, u32Size, "hsvm");
		break;
	case PIXEL_FORMAT_NV12:
		snprintf(szName, u32Size, "nv12");
		break;
	case PIXEL_FORMAT_NV21:
		snprintf(szName, u32Size, "nv21");
		break;
	case PIXEL_FORMAT_NV16:
		snprintf(szName, u32Size, "nv16");
		break;
	case PIXEL_FORMAT_NV61:
		snprintf(szName, u32Size, "nv61");
		break;
	case PIXEL_FORMAT_YUYV:
		snprintf(szName, u32Size, "yuyv");
		break;
	case PIXEL_FORMAT_UYVY:
		snprintf(szName, u32Size, "uyvy");
		break;
	case PIXEL_FORMAT_YVYU:
		snprintf(szName, u32Size, "yvyu");
		break;
	case PIXEL_FORMAT_VYUY:
		snprintf(szName, u32Size, "vyuy");
		break;
	default:
		snprintf(szName, u32Size, "unknown");
		break;
	}
}

static void getBayerName(BAYER_FORMAT_E enBayerFmt, CVI_CHAR *szName, CVI_U32 u32Size)
{
	switch (enBayerFmt) {
	case BAYER_FORMAT_BG:
		snprintf(szName, u32Size, "bg");
		break;
	case BAYER_FORMAT_GB:
		snprintf(szName, u32Size, "gb");
		break;
	case BAYER_FORMAT_GR:
		snprintf(szName, u32Size, "gr");
		break;
	case BAYER_FORMAT_RG:
		snprintf(szName, u32Size, "rg");
		break;
	default:
		snprintf(szName, u32Size, "unknown");
		break;
	}
}

static CVI_S32 _getFrame(MMF_CHN_S *pstChn, VIDEO_FRAME_INFO_S *pstFrameInfo, CVI_S32 s32MilliSec)
{
    if (pstChn->enModId == CVI_ID_VI) {
        return CVI_VI_GetChnFrame(pstChn->s32DevId, pstChn->s32ChnId, pstFrameInfo, s32MilliSec);
    }
    else {
        return CVI_VPSS_GetChnFrame(pstChn->s32DevId, pstChn->s32ChnId, pstFrameInfo, s32MilliSec);
    }
}

static CVI_S32 _releaseFrame(MMF_CHN_S *pstChn, VIDEO_FRAME_INFO_S *pstFrameInfo)
{
    if (pstChn->enModId == CVI_ID_VI) {
        return CVI_VI_ReleaseChnFrame(pstChn->s32DevId, pstChn->s32ChnId, pstFrameInfo);
    }
    else {
        return CVI_VPSS_ReleaseChnFrame(pstChn->s32DevId, pstChn->s32ChnId, pstFrameInfo);
    }
}

static CVI_U32 getPlaneSize(const VIDEO_FRAME_S *pstFrame, CVI_S32 s32Plane)
{
	CVI_U64 u64Size;

	if ((pstFrame->enCompressMode != COMPRESS_MODE_NONE) && (pstFrame->u32Length[s32Plane] != 0))
		return pstFrame->u32Length[s32Plane];

	u64Size = (CVI_U64)pstFrame->u32Stride[s32Plane] * pstFrame->u32Height;
	if ((s32Plane > 0) &&
	    ((pstFrame->enPixelFormat == PIXEL_FORMAT_YUV_PLANAR_420) ||
	     (pstFrame->enPixelFormat == PIXEL_FORMAT_NV12) ||
	     (pstFrame->enPixelFormat == PIXEL_FORMAT_NV21)))
		u64Size >>= 1;

	if (u64Size > 0xFFFFFFFFULL)
		return 0xFFFFFFFFU;
	return (CVI_U32)u64Size;
}

#if MEDIA_DUMP_SD_ENABLED
static CVI_S32 writeAll(int fd, const CVI_U8 *pu8Buf, CVI_U32 u32Size)
{
	CVI_U32 u32Offset = 0;

	while (u32Offset < u32Size) {
		ssize_t s32Written = aos_write(fd, pu8Buf + u32Offset, u32Size - u32Offset);
		if (s32Written <= 0)
			return CVI_FAILURE;
		u32Offset += (CVI_U32)s32Written;
	}

	return CVI_SUCCESS;
}
#endif

static CVI_S32 dumpVideoFrame(const char *pszPrefix, CVI_S32 s32DevId, CVI_S32 s32ChnId,
			      VIDEO_FRAME_INFO_S *pstFrameInfo, CVI_U32 u32Seq, const char *pszExt)
{
	CVI_CHAR szFrameName[192];
	CVI_CHAR szPixFmt[10];
	CVI_S32 s32Ret = CVI_SUCCESS;
	CVI_S32 i;
#if MEDIA_DUMP_SD_ENABLED
	int fd;
	int s32NameLen;
	const char *pszTarget;
#else
	const char *pszTarget = "sd disabled";
#endif

	szFrameName[0] = '\0';
	getFmtName(pstFrameInfo->stVFrame.enPixelFormat, szPixFmt, sizeof(szPixFmt));

#if MEDIA_DUMP_SD_ENABLED
	s32NameLen = snprintf(szFrameName, sizeof(szFrameName),
			      SD_FATFS_MOUNTPOINT"/%s_%d_%d_%ux%u_%s_%u.%s",
			      pszPrefix, s32DevId, s32ChnId,
			      pstFrameInfo->stVFrame.u32Width, pstFrameInfo->stVFrame.u32Height,
			      szPixFmt, u32Seq, pszExt);
	if ((s32NameLen < 0) || ((CVI_U32)s32NameLen >= sizeof(szFrameName))) {
		printf("dump file name is too long\n");
		return CVI_FAILURE;
	}

	fd = aos_open(szFrameName, O_CREAT | O_RDWR | O_TRUNC);
	if (fd < 0) {
		printf("open %s failed\n", szFrameName);
		return CVI_FAILURE;
	}
	pszTarget = szFrameName;
#endif

	printf("dump frame: %s, %ux%u, fmt %s, compress %d, seq %u\n",
	       pszTarget,
	       pstFrameInfo->stVFrame.u32Width, pstFrameInfo->stVFrame.u32Height,
	       szPixFmt, pstFrameInfo->stVFrame.enCompressMode, u32Seq);

	for (i = 0; i < 3; ++i) {
		CVI_U32 u32PlaneSize = getPlaneSize(&pstFrameInfo->stVFrame, i);
		CVI_U8 *pu8VirAddr = pstFrameInfo->stVFrame.pu8VirAddr[i];
		void *pvMapped = NULL;

		if (u32PlaneSize == 0)
			continue;
		if ((pu8VirAddr == NULL) && (pstFrameInfo->stVFrame.u64PhyAddr[i] != 0)) {
			pvMapped = CVI_SYS_Mmap(pstFrameInfo->stVFrame.u64PhyAddr[i], u32PlaneSize);
			pu8VirAddr = (CVI_U8 *)pvMapped;
		}
		if (pu8VirAddr == NULL) {
			printf("plane %d has no valid address\n", i);
			s32Ret = CVI_FAILURE;
			break;
		}

		printf("plane %d: phy 0x%llx, vir %p, stride %u, size %u\n", i,
		       (unsigned long long)pstFrameInfo->stVFrame.u64PhyAddr[i], pu8VirAddr,
		       pstFrameInfo->stVFrame.u32Stride[i], u32PlaneSize);

#if MEDIA_DUMP_SD_ENABLED
		s32Ret = writeAll(fd, pu8VirAddr, u32PlaneSize);
		if (s32Ret != CVI_SUCCESS) {
			printf("write plane %d failed\n", i);
			CVI_SYS_Munmap(pvMapped, u32PlaneSize);
			break;
		}
#endif
		if (pvMapped != NULL)
			CVI_SYS_Munmap(pvMapped, u32PlaneSize);
	}

#if MEDIA_DUMP_SD_ENABLED
	if (s32Ret == CVI_SUCCESS)
		aos_sync(fd);
	aos_close(fd);
#endif

	return s32Ret;
}

static void dumpFrame(MMF_CHN_S *pstChn, CVI_U32 u32FrameCnt)
{
	const CVI_S32 s32MilliSec = 1000;
	VIDEO_FRAME_INFO_S stFrameInfo;
	CVI_U32 u32Seq;

	for (u32Seq = 0; u32Seq < u32FrameCnt; ++u32Seq) {
		if (_getFrame(pstChn, &stFrameInfo, s32MilliSec) != CVI_SUCCESS) {
			printf("Get frame fail\n");
			continue;
		}

		printf("dump frame %u done, cur_ms %u\n", u32Seq, csi_tick_get_ms());
		if (dumpVideoFrame("media_dump", pstChn->s32DevId, pstChn->s32ChnId,
				   &stFrameInfo, u32Seq, "yuv") != CVI_SUCCESS)
			printf("dump frame %u failed\n", u32Seq);

		if (_releaseFrame(pstChn, &stFrameInfo) != CVI_SUCCESS)
			printf("_releaseFrame fail\n");
	}
}
#endif

#if CONFIG_SENSOR_DUAL_SWITCH
CVI_S32 dual_sns_sync_task_callback(VI_SYNC_TASK_DATA_S *data)
{
    if (data->sync_event != VI_SYNC_EVENT_FE_DONE) {
        return 0;
    }

    ISP_SNS_OBJ_S *pSnsObj = NULL;
    ISP_SNS_OBJ_S *pSnsObj2 = NULL;
    PARAM_VI_CFG_S * pstViCfg = PARAM_getViCtx();

    for (CVI_U32 i = 0; i < pstViCfg->u32WorkSnsCnt; i++) {
        if (pstViCfg->pstSensorCfg[i].bDualSwitch) {
            if (!pSnsObj) {
                pSnsObj = pstViCfg->pstSensorCfg[i].pSnsObj;
            }
            else if (!pSnsObj2) {
                pSnsObj2 = pstViCfg->pstSensorCfg[i].pSnsObj;
            }
        }
    }

    if (!pSnsObj || !pSnsObj2) {
        aos_debug_printf("pSnsObj is NULL %p, %p\n", pSnsObj, pSnsObj2);
        return 0;
    }

    if (data->ViPipe == data->value)
        return 0;

    if (data->value == 0) {
        pSnsObj2->pfnStandby(2);
        pSnsObj->pfnRestart(0);
    } else {
        pSnsObj->pfnStandby(0);
        pSnsObj2->pfnRestart(2);
    }
    return 0;
}
#endif


static int _MEDIA_VIDEO_ViInit()
{
    PARAM_VI_CFG_S * pstViCfg = PARAM_getViCtx();
    return MEDIA_VIDEO_ViInit(pstViCfg);
}

int MEDIA_VIDEO_ViInit(PARAM_VI_CFG_S * pstViCfg)
{
    CVI_U8 devNum = 0;
    VI_DEV ViDev = 0;
    VI_CHN ViChn = 0;
    VI_DEV_ATTR_S stViDevAttr[VI_MAX_DEV_NUM];
    ISP_CMOS_SENSOR_IMAGE_MODE_S stSnsrMode[VI_MAX_DEV_NUM] = {0};
    ISP_SNS_OBJ_S *pSnsObj[VI_MAX_DEV_NUM];
    VI_DEV_BIND_PIPE_S stViDevBindAttr;

    if(pstViCfg == NULL) {
        MEDIABUG_PRINTF("%s pstViCfg null err\n",__func__);
        return -1;
    }
    if(pstViCfg->u32WorkSnsCnt == 0) {
        return CVI_SUCCESS;
    }
    printf("[MEDIA_BOOT] VI init begin sensors=%u\n", pstViCfg->u32WorkSnsCnt);
    devNum = pstViCfg->u32WorkSnsCnt;
    for (CVI_U8 i = 0; i < devNum; i++) {
        MEDIA_CHECK_RET(getSnsMode(i, &stSnsrMode[i]), "stSnsrMode fail");
    }

    MEDIA_CHECK_RET(_media_sensor_mipi_init(pstViCfg, devNum),
                    "sensor mipi init failed");
    printf("[MEDIA_BOOT] MIPI init done\n");

    for (CVI_U8 i = 0; i < devNum; i++) {
        pSnsObj[i] = pstViCfg->pstSensorCfg[i].pSnsObj;
        if (!pSnsObj[i]) {
            MEDIABUG_PRINTF("sns obj[%d] is null after sensor init.\n", i);
            return CVI_FAILURE;
        }
    }

    CVI_VI_SetDevNum(devNum);

    for (int i = 0; i < devNum; i++) {
        ViDev = i;

        ViDev = pstViCfg->pstDevInfo[i].u8AttachDev > 0 ?
                VI_MAX_PHY_DEV_NUM + pstViCfg->pstDevInfo[i].u8AttachDev - 1 : i;

        MEDIA_CHECK_RET(getDevAttr(i, &stViDevAttr[ViDev]), "getDevAttr fail");
        memset(&stViDevBindAttr, 0, sizeof(stViDevBindAttr));
        stViDevBindAttr.MipiDev = i;
        stViDevBindAttr.PipeId[0] = i;
        stViDevBindAttr.u32Num = 1;
        printf("[MEDIA_BOOT] VI_SetDevBindAttr dev=%d begin\n", ViDev);
        MEDIA_CHECK_RET(CVI_VI_SetDevBindAttr(ViDev, &stViDevBindAttr),
                        "CVI_VI_SetDevBindAttr fail");
        printf("[MEDIA_BOOT] VI_SetDevBindAttr dev=%d done\n", ViDev);

        stViDevAttr[ViDev].stSynCfg.stTimingBlank.u32VsyncVact =
                stViDevAttr[ViDev].stSize.u32Height;
        stViDevAttr[ViDev].stSynCfg.stTimingBlank.u32HsyncAct =
                stViDevAttr[ViDev].stSize.u32Width;
        stViDevAttr[ViDev].enYuvSceneMode = VI_ISP_YUV_SCENE_ISP;
        stViDevAttr[ViDev].stWDRAttr.enWDRMode = stSnsrMode[i].u8SnsMode;
        printf("[MEDIA_BOOT] VI_SetDevAttr dev=%d begin\n", ViDev);
        MEDIA_CHECK_RET(CVI_VI_SetDevAttr(ViDev, &stViDevAttr[ViDev]), "CVI_VI_SetDevAttr fail");
        printf("[MEDIA_BOOT] VI_SetDevAttr dev=%d done\n", ViDev);
        printf("[MEDIA_BOOT] VI_EnableDev dev=%d begin\n", ViDev);
        MEDIA_CHECK_RET(CVI_VI_EnableDev(ViDev), "CVI_VI_EnableDev fail");
        printf("[MEDIA_BOOT] VI_EnableDev dev=%d done\n", ViDev);
    }

    VI_PIPE_ATTR_S stPipeAttr;

    for (int i = 0; i < devNum; i++) {
        ViDev = pstViCfg->pstDevInfo[i].u8AttachDev > 0 ?
                VI_MAX_PHY_DEV_NUM + pstViCfg->pstDevInfo[i].u8AttachDev - 1 : i;
        MEDIA_CHECK_RET(getPipeAttr(i, &stPipeAttr), "getPipeAttr fail");
        stPipeAttr.enCompressMode = COMPRESS_MODE_NONE;
        stPipeAttr.bNrEn = CVI_TRUE;
        stPipeAttr.bYuvBypassPath = CVI_FALSE;
        printf("[MEDIA_BOOT] VI_CreatePipe pipe=%d begin\n", i);
        MEDIA_CHECK_RET(CVI_VI_CreatePipe(i, &stPipeAttr), "CVI_VI_CreatePipe fail");
        printf("[MEDIA_BOOT] VI_CreatePipe pipe=%d done\n", i);
        printf("[MEDIA_BOOT] VI_StartPipe pipe=%d begin\n", i);
        MEDIA_CHECK_RET(CVI_VI_StartPipe(i), "CVI_VI_StartPipe fail");
        printf("[MEDIA_BOOT] VI_StartPipe pipe=%d done\n", i);
        if (pstViCfg->bFastConverge == CVI_TRUE)
            setFastConvergeAttr(ViDev, CVI_TRUE);
    }

    for (int i = 0; i < devNum; i++) {
        ViDev = pstViCfg->pstDevInfo[i].u8AttachDev > 0 ?
                VI_MAX_PHY_DEV_NUM + pstViCfg->pstDevInfo[i].u8AttachDev - 1 : i;
        ISP_PUB_ATTR_S stPubAttr = { 0 };

        stPubAttr.stWndRect.u32Width = stPubAttr.stSnsSize.u32Width = stViDevAttr[ViDev].stSize.u32Width;
        stPubAttr.stWndRect.u32Height = stPubAttr.stSnsSize.u32Height = stViDevAttr[ViDev].stSize.u32Height;
        if (pstViCfg->pstSensorCfg[i].s32Framerate != 0) {
            stPubAttr.f32FrameRate = pstViCfg->pstSensorCfg[i].s32Framerate;
        } else {
            stPubAttr.f32FrameRate = 30;
        }
        stPubAttr.enBayer = stViDevAttr[ViDev].enBayerFormat;
        stPubAttr.enWDRMode = stViDevAttr[ViDev].stWDRAttr.enWDRMode;
        printf("[MEDIA_BOOT] ISP start pipe=%d begin\n", i);
        MEDIA_CHECK_RET(start_isp(stPubAttr, i), "start_isp fail");
        printf("[MEDIA_BOOT] ISP start pipe=%d done\n", i);
    }

    for (int i = 0; i < devNum; i++) {
        ViDev = pstViCfg->pstDevInfo[i].u8AttachDev > 0 ?
                VI_MAX_PHY_DEV_NUM + pstViCfg->pstDevInfo[i].u8AttachDev - 1 : i;

        if (pSnsObj[i]->pfnMirrorFlip) {
            MEDIA_CHECK_RET(CVI_VI_RegChnFlipMirrorCallBack(i, ViDev,
                            (void *)pSnsObj[i]->pfnMirrorFlip),
                            "CVI_VI_RegChnFlipMirrorCallBack fail");
        }
        if (g_stSnsrSensorFunc[i].pfn_cmos_sensor_init) {
            printf("[MEDIA_BOOT] sensor register init pipe=%d begin\n", i);
            g_stSnsrSensorFunc[i].pfn_cmos_sensor_init(i);
            printf("[MEDIA_BOOT] sensor register init pipe=%d done\n", i);
        }
    }

    VI_CHN_ATTR_S stChnAttr = {0};

    for (int i = 0; i < devNum; i++) {
        ViChn = i;
        ViDev = pstViCfg->pstDevInfo[i].u8AttachDev > 0 ?
                VI_MAX_PHY_DEV_NUM + pstViCfg->pstDevInfo[i].u8AttachDev - 1 : i;
        MEDIA_CHECK_RET(getChnAttr(i, &stChnAttr), "getChnAttr fail");
        stChnAttr.enPixelFormat = PIXEL_FORMAT_NV21;
        stChnAttr.enCompressMode = COMPRESS_MODE_NONE;
        stChnAttr.u32BindVbPool = -1;
        stChnAttr.bSingleVb = CVI_FALSE;
        printf("[MEDIA_BOOT] VI_SetChnAttr pipe=%d chn=%d begin\n", i, ViChn);
        MEDIA_CHECK_RET(CVI_VI_SetChnAttr(i, ViChn, &stChnAttr), "CVI_VI_SetChnAttr fail");
        printf("[MEDIA_BOOT] VI_SetChnAttr pipe=%d chn=%d done\n", i, ViChn);

        if (pstViCfg->pstDevInfo[i].stViLdcCfg.bLdcEn) {
            MEDIABUG_PRINTF("VI LDC is not enabled in phobos3 MW path\n");
        }

        printf("[MEDIA_BOOT] VI_EnableChn pipe=%d chn=%d begin\n", i, ViChn);
        MEDIA_CHECK_RET(CVI_VI_EnableChn(i, ViChn), "CVI_VI_EnableChn fail");
        printf("[MEDIA_BOOT] VI_EnableChn pipe=%d chn=%d done\n", i, ViChn);
        if(pstViCfg->pstSensorCfg[i].u8Rotation != ROTATION_0) {
            MEDIA_CHECK_RET(CVI_VI_SetChnRotation(ViDev,ViChn,pstViCfg->pstSensorCfg[i].u8Rotation),"CVI_VI_SetChnRotation fail");
        }
    }


    int scene_mode = PARAM_getSceneMode();

    for (int i = 0; i < devNum; i++) {
        if (pstViCfg->pstIspCfg[scene_mode].astPQBinDes[i].pIspBinData && pstViCfg->pstIspCfg[scene_mode].astPQBinDes[i].u32IspBinDataLen > 0) {
            MEDIA_CHECK_RET(CVI_BIN_LoadParamFromBinEx(pstViCfg->pstIspCfg[scene_mode].astPQBinDes[i].binID,
                pstViCfg->pstIspCfg[scene_mode].astPQBinDes[i].pIspBinData,
                pstViCfg->pstIspCfg[scene_mode].astPQBinDes[i].u32IspBinDataLen),
                "CVI_BIN_LoadParamFromBinEx(%d) fail", pstViCfg->pstIspCfg[scene_mode].astPQBinDes[i].binID);
        }

    }

    for (int i = 0; i < devNum; i++) {
        ViDev = pstViCfg->pstDevInfo[i].u8AttachDev > 0 ?
                VI_MAX_PHY_DEV_NUM + pstViCfg->pstDevInfo[i].u8AttachDev - 1 : i;
        if(pstViCfg->pstIspCfg[scene_mode].bMonoSet[i]) {
            MEDIA_VIDEO_ViSetImageMono(ViDev);
        }
    }

#if CONFIG_SENSOR_DUAL_SWITCH
    static VI_SYNC_TASK_NODE_S stSyncTask;
    stSyncTask.name = "sns_switch0";
    stSyncTask.isp_sync_task_call_back = dual_sns_sync_task_callback;

    static VI_SYNC_TASK_NODE_S stSyncTask1;
    stSyncTask1.name = "sns_switch1";
    stSyncTask1.isp_sync_task_call_back = dual_sns_sync_task_callback;

    MEDIA_CHECK_RET(CVI_VI_RegSyncTask(0, &stSyncTask), "CVI_VI_RegSyncTask fail");
    MEDIA_CHECK_RET(CVI_VI_RegSyncTask(2, &stSyncTask1), "CVI_VI_RegSyncTask fail");
#endif
    printf("[MEDIA_BOOT] VI init done\n");
    return CVI_SUCCESS;
}

int MEDIA_VIDEO_ViSetImageMono(VI_PIPE ViPipe)
{
    CVI_S32 s32Ret = CVI_SUCCESS;
    ISP_MONO_ATTR_S stMonoAttr;
	stMonoAttr.Enable = 1;
	s32Ret = CVI_ISP_SetMonoAttr(ViPipe, &stMonoAttr);
	if (s32Ret != CVI_SUCCESS) {
		printf("SetMonoAttr pipe(%d) failed with %#x!\n", ViPipe, s32Ret);
		return s32Ret;
	}

    return s32Ret;
}

int MEDIA_VIDEO_ViDeinit(PARAM_VI_CFG_S* pstViCfg) {
	VI_DEV ViDev = 0;
	VI_CHN ViChn = 0;
	CVI_S32 ret = CVI_SUCCESS;
	CVI_U8 i = 0;

	if (pstViCfg == NULL) {
		return CVI_FAILURE;
	}
	if (pstViCfg->u32WorkSnsCnt == 0) {
		return CVI_SUCCESS;
	}
	for (i = 0; i < pstViCfg->u32WorkSnsCnt; i++) {
		ViChn = i;
		ViDev = pstViCfg->pstDevInfo[i].u8AttachDev > 0
				  ? VI_MAX_PHY_DEV_NUM + pstViCfg->pstDevInfo[i].u8AttachDev - 1
				  : i;
		MEDIA_CHECK_RET(stop_isp(ViDev), "stop_isp fail");
		ret = CVI_VI_DisableChn(ViDev, ViChn);
		if (ret != CVI_SUCCESS) {
			MEDIABUG_PRINTF("CVI_VI_DisableChn FAIL!\n");
			return CVI_FAILURE;
		}

		MEDIA_CHECK_RET(CVI_VI_DestroyPipe(ViDev), "CVI_VI_DestroyPipe fail");
		//disable vi_dev
		MEDIA_CHECK_RET(CVI_VI_DisableDev(ViDev), "CVI_VI_DisableDev fail");
		MEDIA_CHECK_RET(CVI_VI_UnRegChnFlipMirrorCallBack(0, ViDev),
						"CVI_VI_UnRegChnFlipMirrorCallBack");
	}

	return CVI_SUCCESS;
}

static int _MEDIA_VIDEO_ViDeInit()
{
    PARAM_VI_CFG_S * pstViCfg = PARAM_getViCtx();
    return MEDIA_VIDEO_ViDeinit(pstViCfg);
}

extern int osal_driver_init(void);
extern void osal_driver_exit(void);
extern int driver_cif_init(void);
extern void driver_cif_exit(void);
extern int vc_driver_init(void);
extern void vc_driver_exit(void);

int MEDIA_VIDEO_Driver_Init()
{
    MEDIA_CHECK_RET(osal_driver_init(), "osal_driver_init failed");
    MEDIA_CHECK_RET(base_driver_init(), "base_driver_init failed");
    MEDIA_CHECK_RET(sys_driver_init(), "sys_driver_init failed");
    MEDIA_CHECK_RET(snsr_i2c_driver_init(), "snsr_i2c_driver_init failed");
    MEDIA_CHECK_RET(vc_driver_init(), "vc_driver_init failed");
    MEDIA_CHECK_RET(driver_cif_init(), "driver_cif_init failed");
    MEDIA_CHECK_RET(vi_driver_init(), "vi_driver_init failed");
    MEDIA_CHECK_RET(vpss_driver_init(), "vpss_driver_init failed");
    MEDIA_CHECK_RET(rgn_driver_init(), "rgn_driver_init failed");
    MEDIA_CHECK_RET(ldc_driver_init(), "ldc_driver_init failed");
    return CVI_SUCCESS;
}

int MEDIA_VIDEO_Driver_Deinit()
{
    ldc_driver_exit();
    rgn_driver_exit();
    vpss_driver_exit();
    vi_driver_exit();
    driver_cif_exit();
    vc_driver_exit();
    snsr_i2c_driver_exit();
    sys_driver_exit();
    base_driver_exit();
    osal_driver_exit();
    return CVI_SUCCESS;
}


static int _MEDIA_VIDEO_SysVbInit()
{
    PARAM_SYS_CFG_S * pstSysCtx = PARAM_getSysCtx();
    return MEDIA_VIDEO_SysVbInit(pstSysCtx);
}

int MEDIA_VIDEO_SysVbInit(PARAM_SYS_CFG_S * pstSysCtx)
{
    VI_VPSS_MODE_S stVIVPSSMode = {0};
    PARAM_VI_CFG_S *pstViCfg = PARAM_getViCtx();
    CVI_U32 	u32BlkSize;
    CVI_U32 	u32RotBlkSize;
    VB_CONFIG_S stVbConfig;
    CVI_U32 i = 0;
    CVI_U16 width;
    CVI_U16 height;

    if(pstSysCtx == NULL) {
        return CVI_SUCCESS;
    }

	LOG_LEVEL_CONF_S stConf = {CVI_ID_VPSS, 1, "vpss"};
    MEDIA_CHECK_RET(CVI_LOG_SetLevelConf(&stConf), "CVI_LOG_SetLevelConf failed\n");

    MEDIA_CHECK_RET(CVI_SYS_Init(), "CVI_SYS_Init failed\n");

    printf("[MEDIA_BOOT] sensor driver setup begin\n");
    MEDIA_CHECK_RET(_media_sensor_drv_init(pstViCfg), "sensor driver init failed");
    printf("[MEDIA_BOOT] sensor driver setup done\n");

    //vb init
    memset(&stVbConfig, 0, sizeof(VB_CONFIG_S));
    stVbConfig.u32MaxPoolCnt = pstSysCtx->u8VbPoolCnt;
    for(i = 0 ; i<stVbConfig.u32MaxPoolCnt ; i++) {
        width = ALIGN(pstSysCtx->pstVbPool[i].u16width, DEFAULT_ALIGN);
        height = ALIGN(pstSysCtx->pstVbPool[i].u16height, DEFAULT_ALIGN);
        u32BlkSize = COMMON_GetPicBufferSize(width, height, pstSysCtx->pstVbPool[i].fmt,
            pstSysCtx->pstVbPool[i].enBitWidth, pstSysCtx->pstVbPool[i].enCmpMode, DEFAULT_ALIGN);
        u32RotBlkSize = COMMON_GetPicBufferSize(height, width,pstSysCtx->pstVbPool[i].fmt,
            pstSysCtx->pstVbPool[i].enBitWidth, pstSysCtx->pstVbPool[i].enCmpMode, DEFAULT_ALIGN);
        u32BlkSize = MAX2(u32BlkSize, u32RotBlkSize);
        stVbConfig.astCommPool[i].u32BlkSize	= u32BlkSize;
        stVbConfig.astCommPool[i].u32BlkCnt = pstSysCtx->pstVbPool[i].u8VbBlkCnt;
    }
    printf("[MEDIA_BOOT] VB_SetConfig begin pools=%u\n", stVbConfig.u32MaxPoolCnt);
    MEDIA_CHECK_RET(CVI_VB_SetConfig(&stVbConfig), "CVI_VB_SetConfig failed\n");
    printf("[MEDIA_BOOT] VB_SetConfig done\n");
    printf("[MEDIA_BOOT] VB_Init begin\n");
    MEDIA_CHECK_RET(CVI_VB_Init(), "CVI_VB_Init failed\n");
    printf("[MEDIA_BOOT] VB_Init done\n");

    for(i = 0; i < pstSysCtx->u8ViCnt; i++) {
        stVIVPSSMode.aenMode[i] = pstSysCtx->stVIVPSSMode.aenMode[i];
    }
    printf("[MEDIA_BOOT] SYS_SetVIVPSSMode begin\n");
    MEDIA_CHECK_RET(CVI_SYS_SetVIVPSSMode(&stVIVPSSMode),"CVI_SYS_SetVIVPSSMode failed\n");

	printf("[MEDIA_BOOT] VPSS_SetMode begin\n");
	MEDIA_CHECK_RET(CVI_VPSS_SetMode(&pstSysCtx->stVPSSMode), "CVI_VPSS_SetMode failed\n");
    printf("[MEDIA_BOOT] SysVb init done\n");
    return CVI_SUCCESS;
}

int MEDIA_VIDEO_SysVbDeinit()
{
    CVI_VB_Exit();
    CVI_SYS_Exit();
    return CVI_SUCCESS;
}

#if CONFIG_APP_VPSS_SUPPORT
int _MEDIA_VIDEO_VpssInit()
{
    PARAM_VPSS_CFG_S * pstVpssCtx = PARAM_getVpssCtx();
    return MEDIA_VIDEO_VpssInit(pstVpssCtx);
}

int MEDIA_VIDEO_VpssInit(PARAM_VPSS_CFG_S * pstVpssCtx)
{
    VPSS_GRP VpssGrp = 0;
    VI_DEV_ATTR_S stViDevAttr = {0};
    VPSS_GRP_ATTR_S * pstVpssGrp = NULL;
    VPSS_CHN_ATTR_S * pstVpssChn = NULL;
    CVI_U8 i = 0;
    CVI_U8 j = 0;


    if(pstVpssCtx == NULL) {
        MEDIABUG_PRINTF("********MEDIA_VIDEO_VpssInit pstVpssCtx NULL err \n");
        return -1;
    }
    if (pstVpssCtx->u8GrpCnt == 0) {
        return CVI_SUCCESS;
    }
    printf("[MEDIA_BOOT] VPSS init begin groups=%u\n", pstVpssCtx->u8GrpCnt);

    for(i = 0; i < pstVpssCtx->u8GrpCnt; i++) {
        pstVpssGrp = &pstVpssCtx->pstVpssGrpCfg[i].stVpssGrpAttr;
        VpssGrp = pstVpssCtx->pstVpssGrpCfg[i].VpssGrp;
        if(pstVpssCtx->pstVpssGrpCfg[i].s32BindVidev != -1) {
			MEDIA_CHECK_RET(getDevAttr(pstVpssCtx->pstVpssGrpCfg[i].s32BindVidev, &stViDevAttr),
							"getDevAttr fail");
			if(pstVpssCtx->pstVpssGrpCfg[i].u8ViRotation == ROTATION_90) {
                pstVpssGrp->u32MaxW = stViDevAttr.stSize.u32Height;
                pstVpssGrp->u32MaxH = stViDevAttr.stSize.u32Width;
            } else {
                pstVpssGrp->u32MaxW = stViDevAttr.stSize.u32Width;
                pstVpssGrp->u32MaxH = stViDevAttr.stSize.u32Height;
            }
        }
        printf("[MEDIA_BOOT] VPSS_CreateGrp grp=%d begin\n", VpssGrp);
        MEDIA_CHECK_RET(CVI_VPSS_CreateGrp(VpssGrp, pstVpssGrp), "CVI_VPSS_CreateGrp failed\n");
        printf("[MEDIA_BOOT] VPSS_CreateGrp grp=%d done\n", VpssGrp);

		// Set Vpss Grp[i] Crop Configuration
		if(pstVpssCtx->pstVpssGrpCfg[i].stVpssGrpCropInfo.bEnable == CVI_TRUE) {
			MEDIA_CHECK_RET(CVI_VPSS_SetGrpCrop(VpssGrp, &pstVpssCtx->pstVpssGrpCfg[i].stVpssGrpCropInfo), "CVI_VPSS_SetGrpCrop failed\n");
		}

        for(j = 0; j < pstVpssCtx->pstVpssGrpCfg[i].u8ChnCnt; j++) {
            pstVpssChn = &pstVpssCtx->pstVpssGrpCfg[i].pstChnCfg[j].stVpssChnAttr;
            MEDIA_CHECK_RET(CVI_VPSS_SetChnAttr(VpssGrp, j, pstVpssChn), "CVI_VPSS_SetChnAttr failed\n");
            if (pstVpssCtx->pstVpssGrpCfg[i].pstChnCfg[j].stVpssChnBufWrap.bEnable) {
                MEDIA_CHECK_RET(CVI_VPSS_SetChnBufWrapAttr(VpssGrp, j,
                    &pstVpssCtx->pstVpssGrpCfg[i].pstChnCfg[j].stVpssChnBufWrap),
                    "CVI_VPSS_SetChnBufWrapAttr failed\n");
            }

            if (pstVpssCtx->pstVpssGrpCfg[i].pstChnCfg[j].stVpssLdcCfg.bLdcEn) {
                MEDIABUG_PRINTF("VPSS LDC is not enabled in phobos3 MW path\n");
            }
            MEDIA_CHECK_RET(CVI_VPSS_EnableChn(VpssGrp, j), "CVI_VPSS_EnableChn failed\n");
            CVI_VPSS_SetChnScaleCoefLevel(i, j, VPSS_SCALE_COEF_BICUBIC);
            if(pstVpssCtx->pstVpssGrpCfg[i].pstChnCfg[j].u8Rotation != ROTATION_0) {
                CVI_VPSS_SetChnRotation(VpssGrp, j, pstVpssCtx->pstVpssGrpCfg[i].pstChnCfg[j].u8Rotation);
            }
			// Set VPSS Grp[i] Chn[j] Crop Configuration
			if (pstVpssCtx->pstVpssGrpCfg[i].pstChnCfg[j].stVpssChnCropInfo.bEnable == CVI_TRUE) {
				MEDIA_CHECK_RET(CVI_VPSS_SetChnCrop(VpssGrp, j, &pstVpssCtx->pstVpssGrpCfg[i].pstChnCfg[j].stVpssChnCropInfo), "CVI_VPSS_SetChnCrop failed\n");
			}
        }
        printf("[MEDIA_BOOT] VPSS_StartGrp grp=%d begin\n", VpssGrp);
        MEDIA_CHECK_RET(CVI_VPSS_StartGrp(VpssGrp), "CVI_VPSS_StartGrp failed\n");
        printf("[MEDIA_BOOT] VPSS_StartGrp grp=%d done\n", VpssGrp);
        if(pstVpssCtx->pstVpssGrpCfg[i].bBindMode == CVI_TRUE) {
            MEDIA_CHECK_RET(CVI_SYS_Bind(&pstVpssCtx->pstVpssGrpCfg[i].astChn[0], &pstVpssCtx->pstVpssGrpCfg[i].astChn[1]), "CVI_SYS_Bind err");
        }
    }
    printf("[MEDIA_BOOT] VPSS init done\n");
    return CVI_SUCCESS;
}

int MEDIA_VIDEO_VpssDeinit(PARAM_VPSS_CFG_S * pstVpssCtx)
{
    CVI_S32 i,j;
    CVI_S32 s32Ret = CVI_SUCCESS;
    PARAM_VPSS_GRP_CFG_S *pstVpssGrpCfg = NULL;

    if(pstVpssCtx == NULL) {
        return CVI_FAILURE;
    }
    if (pstVpssCtx->u8GrpCnt == 0) {
        return CVI_SUCCESS;
    }
    for (i = 0; i < pstVpssCtx->u8GrpCnt; i++) {
        pstVpssGrpCfg = &pstVpssCtx->pstVpssGrpCfg[i];
        if(pstVpssCtx->pstVpssGrpCfg[i].bBindMode == CVI_TRUE) {
            MEDIA_CHECK_RET(CVI_SYS_UnBind(&pstVpssCtx->pstVpssGrpCfg[i].astChn[0], &pstVpssCtx->pstVpssGrpCfg[i].astChn[1]),"CVI_SYS_UnBind fail");
        }
        for(j = 0; j < pstVpssGrpCfg->u8ChnCnt; j++) {
            s32Ret = CVI_VPSS_DisableChn(pstVpssGrpCfg->VpssGrp,j);
            if (s32Ret != CVI_SUCCESS) {
                MEDIABUG_PRINTF("CVI_VPSS_DISABLE_CHN[%d][%d] fialed with %#x\n",pstVpssGrpCfg->VpssGrp,j,s32Ret);
                continue;
            }
        }
        s32Ret = CVI_VPSS_StopGrp(pstVpssGrpCfg->VpssGrp);
        if (s32Ret != CVI_SUCCESS) {
            MEDIABUG_PRINTF("CVI_VPSS_StopGrp[%d] fialed with %#x\n",pstVpssGrpCfg->VpssGrp,s32Ret);
            return CVI_FAILURE;
        }
        s32Ret = CVI_VPSS_DestroyGrp(pstVpssGrpCfg->VpssGrp);
        if (s32Ret != CVI_SUCCESS) {
            MEDIABUG_PRINTF("CVI_VPSS_DestroyGrp[%d] fialed with %#x\n",pstVpssGrpCfg->VpssGrp,s32Ret);
            return CVI_FAILURE;
        }
    }
    return CVI_SUCCESS;
}

static int _MEDIA_VIDEO_VpssDeinit()
{
    PARAM_VPSS_CFG_S * pstVpssCtx = PARAM_getVpssCtx();
    return MEDIA_VIDEO_VpssDeinit(pstVpssCtx);
}
#endif


int MEDIA_VIDEO_VoInit(PARAM_VO_CFG_S * pstVoCtx)
{
    //vo init
    CVI_S32 i = 0;
    CVI_S32 j = 0;
    VO_CONFIG_S * pstVoConfig = NULL;
    VO_VIDEO_LAYER_ATTR_S * pstLayerAttr = NULL;
    VO_CHN_ATTR_S * pstVOChnAttr = NULL;

    if(pstVoCtx == NULL) {
        return CVI_FAILURE;
    }

    if (pstVoCtx->u8VoCnt == 0) {
        return CVI_SUCCESS;
    }
    for(i = 0 ;i < pstVoCtx->u8VoCnt;i++) {
        pstVoConfig = &pstVoCtx->pstVoCfg[i].stVoConfig;
        pstLayerAttr = &pstVoCtx->pstVoCfg[i].stLayerAttr;
        MEDIA_CHECK_RET(CVI_VO_SetPubAttr(pstVoConfig->VoDev, &pstVoConfig->stVoPubAttr),"CVI_VO_SetPubAttr failed!\n");
        MEDIA_CHECK_RET(CVI_VO_Enable(pstVoConfig->VoDev), "CVI_VO_Enable failed!\n");
        MEDIA_CHECK_RET(CVI_VO_SetDisplayBufLen(pstVoCtx->pstVoCfg[i].VoLayer, pstVoConfig->u32DisBufLen),"CVI_VO_SetDisplayBufLen failed!\n");
        MEDIA_CHECK_RET(CVI_VO_SetVideoLayerAttr(pstVoCtx->pstVoCfg[i].VoLayer, pstLayerAttr),
            "CVI_VO_SetVideoLayerAttr failed!\n");
        MEDIA_CHECK_RET(CVI_VO_EnableVideoLayer(pstVoCtx->pstVoCfg[i].VoLayer),
            "CVI_VO_EnableVideoLayer failed!\n");
        for(j = 0; j < pstVoCtx->pstVoCfg[i].u8ChnCnt; j++) {
            pstVOChnAttr = &pstVoCtx->pstVoCfg[i].pstVOChnAttr[j];
            MEDIA_CHECK_RET(CVI_VO_SetChnAttr(pstVoCtx->pstVoCfg[i].VoLayer, j, pstVOChnAttr),
            "CVI_VO_SetChnAttr failed!\n");
            CVI_VO_SetChnRotation(pstVoCtx->pstVoCfg[i].VoLayer,j,pstVoCtx->pstVoCfg[i].u8ChnRotation);
            MEDIA_CHECK_RET(CVI_VO_EnableChn(pstVoCtx->pstVoCfg[i].VoLayer, j), "CVI_VO_EnableChn failed!\n");
        }
        MEDIA_CHECK_RET(CVI_SYS_Bind(&pstVoCtx->pstVoCfg[i].stSrcChn, &pstVoCtx->pstVoCfg[i].stDestChn), "CVI_SYS_Bind(VPSS-VO)");
    }
    MEDIABUG_PRINTF("******start vo******\n");
    return CVI_SUCCESS;
}

static int _MEDIA_VIDEO_VoInit()
{
#if (CONFIG_APP_VO_SUPPORT == 0)
    return 0;
#endif
    PARAM_VO_CFG_S * pstVoCtx = PARAM_getVoCtx();
    return MEDIA_VIDEO_VoInit(pstVoCtx);
}

int MEDIA_VIDEO_VoDeinit(PARAM_VO_CFG_S * pstVoCtx)
{
#if (CONFIG_APP_VO_SUPPORT == 0)
    return 0;
#endif
    CVI_S32 i = 0;
    CVI_S32 j = 0;
    VO_DEV VoDev = 0;
    VO_LAYER VoLayer = 0;
    VO_CHN VoChn = 0;

    if(!pstVoCtx) {
        return CVI_FAILURE;
    }
    if (pstVoCtx->u8VoCnt == 0) {
        return CVI_SUCCESS;
    }
    for(i = 0 ;i < pstVoCtx->u8VoCnt;i++) {
        VoDev = pstVoCtx->pstVoCfg[i].stVoConfig.VoDev;
        VoLayer = pstVoCtx->pstVoCfg[i].VoLayer;
        MEDIA_CHECK_RET(CVI_SYS_UnBind(&pstVoCtx->pstVoCfg[i].stSrcChn, &pstVoCtx->pstVoCfg[i].stDestChn), "CVI_SYS_UnBind(VPSS-VO) fail");
        for(j = 0; j < pstVoCtx->pstVoCfg[i].u8ChnCnt; j++) {
            VoChn = j ;
            MEDIA_CHECK_RET(CVI_VO_DisableChn(VoLayer, VoChn), "CVI_VO_DisableChn failed!\n");
        }
        MEDIA_CHECK_RET(CVI_VO_DisableVideoLayer(VoLayer), "CVI_VO_DisableVideoLayer failed!\n");
        MEDIA_CHECK_RET(CVI_VO_Disable(VoDev), "CVI_VO_Disable failed!\n");
    }
    MEDIABUG_PRINTF("******stop vo******\n");
    return CVI_SUCCESS;
}

static int _MEDIA_VIDEO_VoDeinit()
{
    PARAM_VO_CFG_S * pstVoCtx = PARAM_getVoCtx();
    return MEDIA_VIDEO_VoDeinit(pstVoCtx);
}


#if CONFIG_APP_VENC_SUPPORT
int MEDIA_VIDEO_VencGetStream(int VencChn,VENC_STREAM_S *pstStreamFrame,unsigned int blocktimeMs);

// static void *streamProc(void *args)
// {
//     int chn = *((int *)args);
//     VENC_STREAM_S stStream = {0};
//     CVI_CHAR cName[32] = {0};
//     snprintf(cName, sizeof(cName), "venc_stmproc_%d", chn);
// 	prctl(PR_SET_NAME, cName);

//     while(1) {
//         if(MEDIA_VIDEO_VencGetStream(chn, &stStream, 200) == CVI_SUCCESS) {
//             // SendToRtsp(chn,&stStream);
//             MEDIA_VIDEO_VencReleaseStream(chn,&stStream);
//         }
//         usleep(33*1000);
//     }
//     return 0;
// }

int MEDIA_VIDEO_VencChnInit(PARAM_VENC_CFG_S *pstVencCfg,int VencChn)
{
    VENC_CHN_ATTR_S stAttr = {0};
    VENC_PARAM_MOD_S stModParam = {0};
    VENC_RC_PARAM_S stRcParam = {0};
    VENC_REF_PARAM_S stRefParam = {0};
    VENC_CHN_PARAM_S stChnParam = {0};
    VENC_ROI_ATTR_S stRoiAttr = {0};
#if !CONFIG_DISABLE_VENC_H265
    VENC_H265_VUI_S stH265Vui = {0};
#endif
#if !CONFIG_DISABLE_VENC_H264
    VENC_H264_ENTROPY_S stH264EntropyEnc = {0};
    VENC_H264_VUI_S stH264Vui = {0};
#endif
    VENC_JPEG_PARAM_S stJpegParam = {0};
// #if !(CONFIG_USBD_UVC)
    VENC_RECV_PIC_PARAM_S stRecvParam = {0};
// #endif
    VPSS_CHN_ATTR_S stVpssChnAttr = {0};
    MMF_CHN_S stSrcChn;
    MMF_CHN_S stDestChn;
    ROTATION_E enRotation;
    PARAM_VENC_CHN_CFG_S *pstVecncChnCtx = NULL;

    if(!pstVencCfg) {
        return CVI_FAILURE;
    }
    if (VencChn >= pstVencCfg->s32VencChnCnt) {
        return CVI_FAILURE;
    }
    if(pstVencCfg->s32VencChnCnt == 0) {
        return CVI_SUCCESS;
    }
    pstVecncChnCtx = &pstVencCfg->pstVencChnCfg[VencChn];

    if(pstVecncChnCtx == NULL) {
        return CVI_FAILURE;
    }

    VencChn = pstVecncChnCtx->stChnParam.u8VencChn;
    if((pstVecncChnCtx->stChnParam.u8ModId == CVI_ID_VPSS || pstVecncChnCtx->stChnParam.u8ModId == 0) && pstVecncChnCtx->stChnParam.u16Width == 0 &&  pstVecncChnCtx->stChnParam.u16Height == 0) {
        printf("[MEDIA_BOOT] VENC chn=%d VPSS_GetChnAttr dev=%u chn=%u begin\n",
               VencChn, pstVecncChnCtx->stChnParam.u8DevId,
               pstVecncChnCtx->stChnParam.u8DevChnid);
        if (CVI_VPSS_GetChnAttr(pstVecncChnCtx->stChnParam.u8DevId, pstVecncChnCtx->stChnParam.u8DevChnid, &stVpssChnAttr) != CVI_SUCCESS) {
            return MEDIA_VIDEO_RET_DEFER;
        }
        printf("[MEDIA_BOOT] VENC chn=%d VPSS_GetChnAttr done size=%ux%u\n",
               VencChn, stVpssChnAttr.u32Width, stVpssChnAttr.u32Height);
        // if VPSS enable rotation, need exchange width and height
        printf("[MEDIA_BOOT] VENC chn=%d VPSS_GetChnRotation begin\n", VencChn);
        MEDIA_CHECK_RET(CVI_VPSS_GetChnRotation(pstVecncChnCtx->stChnParam.u8DevId, pstVecncChnCtx->stChnParam.u8DevChnid, &enRotation), "CVI_VPSS_GetChnRotation");
        printf("[MEDIA_BOOT] VENC chn=%d VPSS_GetChnRotation done\n", VencChn);
        if (ROTATION_90 == enRotation || ROTATION_270 == enRotation) {
            pstVecncChnCtx->stChnParam.u16Width = (CVI_U16)stVpssChnAttr.u32Height;
            pstVecncChnCtx->stChnParam.u16Height = (CVI_U16)stVpssChnAttr.u32Width;
        } else {
            pstVecncChnCtx->stChnParam.u16Height = (CVI_U16)stVpssChnAttr.u32Height;
            pstVecncChnCtx->stChnParam.u16Width = (CVI_U16)stVpssChnAttr.u32Width;
        }
    }

    stAttr.stVencAttr.enType = pstVecncChnCtx->stChnParam.u16EnType;

    stAttr.stVencAttr.u32MaxPicWidth = pstVecncChnCtx->stChnParam.u16Width;
    stAttr.stVencAttr.u32MaxPicHeight = pstVecncChnCtx->stChnParam.u16Height;

    stAttr.stVencAttr.u32BufSize = pstVecncChnCtx->stChnParam.u32BitStreamBufSize;
    stAttr.stVencAttr.u32Profile = pstVecncChnCtx->stChnParam.u8Profile;
    stAttr.stVencAttr.bByFrame = CVI_TRUE;
    stAttr.stVencAttr.u32PicWidth = pstVecncChnCtx->stChnParam.u16Width;
    stAttr.stVencAttr.u32PicHeight = pstVecncChnCtx->stChnParam.u16Height;
    stAttr.stVencAttr.bSingleCore = 0;
    stAttr.stVencAttr.bEsBufQueueEn = 1;
    if (pstVecncChnCtx->stChnParam.u16EnType == PT_H264 || pstVecncChnCtx->stChnParam.u16EnType == PT_H265) {
        stAttr.stVencAttr.bIsoSendFrmEn = 1;
    } else {
        stAttr.stVencAttr.bIsoSendFrmEn = 0;
    }

    stAttr.stRcAttr.enRcMode = pstVecncChnCtx->stRcParam.u16RcMode;
    switch (pstVecncChnCtx->stChnParam.u16EnType) {
        case PT_H264: {
            if (stAttr.stRcAttr.enRcMode == VENC_RC_MODE_H264CBR) {
                stAttr.stRcAttr.stH264Cbr.bVariFpsEn = pstVecncChnCtx->stRcParam.u8VariFpsEn;
                stAttr.stRcAttr.stH264Cbr.u32SrcFrameRate = pstVecncChnCtx->stRcParam.u8SrcFrameRate;
                stAttr.stRcAttr.stH264Cbr.fr32DstFrameRate = pstVecncChnCtx->stRcParam.u8DstFrameRate;
                stAttr.stRcAttr.stH264Cbr.u32BitRate = pstVecncChnCtx->stRcParam.u32BitRate;
                stAttr.stRcAttr.stH264Cbr.u32Gop = pstVecncChnCtx->stRcParam.u16Gop;
                stAttr.stRcAttr.stH264Cbr.u32StatTime = pstVecncChnCtx->stRcParam.u8StartTime;
            } else if (stAttr.stRcAttr.enRcMode == VENC_RC_MODE_H264VBR) {
                stAttr.stRcAttr.stH264Vbr.bVariFpsEn = pstVecncChnCtx->stRcParam.u8VariFpsEn;
                stAttr.stRcAttr.stH264Vbr.u32SrcFrameRate = pstVecncChnCtx->stRcParam.u8SrcFrameRate;
                stAttr.stRcAttr.stH264Vbr.fr32DstFrameRate = pstVecncChnCtx->stRcParam.u8DstFrameRate;
                stAttr.stRcAttr.stH264Vbr.u32MaxBitRate = pstVecncChnCtx->stRcParam.u32BitRate;
                stAttr.stRcAttr.stH264Vbr.u32Gop = pstVecncChnCtx->stRcParam.u16Gop;
                stAttr.stRcAttr.stH264Vbr.u32StatTime = pstVecncChnCtx->stRcParam.u8StartTime;
            } else {
                return CVI_FAILURE;
            }
            stAttr.stVencAttr.stAttrH264e.bSingleLumaBuf = 0;
            break;
        }

        case PT_H265: {
            if (stAttr.stRcAttr.enRcMode == VENC_RC_MODE_H265CBR) {
                stAttr.stRcAttr.stH265Cbr.bVariFpsEn = pstVecncChnCtx->stRcParam.u8VariFpsEn;
                stAttr.stRcAttr.stH265Cbr.u32SrcFrameRate = pstVecncChnCtx->stRcParam.u8SrcFrameRate;
                stAttr.stRcAttr.stH265Cbr.fr32DstFrameRate = pstVecncChnCtx->stRcParam.u8DstFrameRate;
                stAttr.stRcAttr.stH265Cbr.u32BitRate = pstVecncChnCtx->stRcParam.u32BitRate;
                stAttr.stRcAttr.stH265Cbr.u32Gop = pstVecncChnCtx->stRcParam.u16Gop;
                stAttr.stRcAttr.stH265Cbr.u32StatTime = pstVecncChnCtx->stRcParam.u8StartTime;
            } else if (stAttr.stRcAttr.enRcMode == VENC_RC_MODE_H265VBR) {
                stAttr.stRcAttr.stH265Vbr.bVariFpsEn = pstVecncChnCtx->stRcParam.u8VariFpsEn;
                stAttr.stRcAttr.stH265Vbr.u32SrcFrameRate = pstVecncChnCtx->stRcParam.u8SrcFrameRate;
                stAttr.stRcAttr.stH265Vbr.fr32DstFrameRate = pstVecncChnCtx->stRcParam.u8DstFrameRate;
                stAttr.stRcAttr.stH265Vbr.u32MaxBitRate = pstVecncChnCtx->stRcParam.u32BitRate;
                stAttr.stRcAttr.stH265Vbr.u32Gop = pstVecncChnCtx->stRcParam.u16Gop;
                stAttr.stRcAttr.stH265Vbr.u32StatTime = pstVecncChnCtx->stRcParam.u8StartTime;
            } else {
                return CVI_FAILURE;
            }
            break;
        }

        case PT_MJPEG: {
            if (stAttr.stRcAttr.enRcMode == VENC_RC_MODE_MJPEGCBR) {
                stAttr.stRcAttr.stMjpegCbr.bVariFpsEn = pstVecncChnCtx->stRcParam.u8VariFpsEn;
                stAttr.stRcAttr.stMjpegCbr.fr32DstFrameRate = pstVecncChnCtx->stRcParam.u8DstFrameRate;
                stAttr.stRcAttr.stMjpegCbr.u32BitRate = pstVecncChnCtx->stRcParam.u32BitRate;
                stAttr.stRcAttr.stMjpegCbr.u32StatTime = pstVecncChnCtx->stRcParam.u8StartTime;
            } else if (stAttr.stRcAttr.enRcMode == VENC_RC_MODE_MJPEGFIXQP) {
                stAttr.stRcAttr.stMjpegFixQp.bVariFpsEn = pstVecncChnCtx->stRcParam.u8VariFpsEn;
                stAttr.stRcAttr.stMjpegFixQp.fr32DstFrameRate = pstVecncChnCtx->stRcParam.u8DstFrameRate;
                stAttr.stRcAttr.stMjpegFixQp.u32Qfactor = pstVecncChnCtx->stRcParam.u8Qfactor;
            } else if (stAttr.stRcAttr.enRcMode == VENC_RC_MODE_MJPEGVBR) {
		stAttr.stRcAttr.stMjpegVbr.bVariFpsEn = pstVecncChnCtx->stRcParam.u8VariFpsEn;
		stAttr.stRcAttr.stMjpegVbr.fr32DstFrameRate = pstVecncChnCtx->stRcParam.u8DstFrameRate;
		stAttr.stRcAttr.stMjpegVbr.u32MaxBitRate = pstVecncChnCtx->stRcParam.u32MaxBitRate;
		stAttr.stRcAttr.stMjpegVbr.u32StatTime = pstVecncChnCtx->stRcParam.u8StartTime;
            } else {
                return CVI_FAILURE;
            }
            break;
        }

        case PT_JPEG: {
            stAttr.stVencAttr.stAttrJpege.bSupportDCF = CVI_FALSE;
            stAttr.stVencAttr.stAttrJpege.enReceiveMode = VENC_PIC_RECEIVE_SINGLE;
            stAttr.stVencAttr.stAttrJpege.stMPFCfg.u8LargeThumbNailNum = 0;
            break;
        }

        default : {
            return CVI_FAILURE;
        }
    }
    stAttr.stGopAttr.enGopMode = pstVecncChnCtx->stGopParam.u16gopMode;
    stAttr.stGopAttr.stNormalP.s32IPQpDelta = pstVecncChnCtx->stGopParam.s8IPQpDelta;

    switch (pstVecncChnCtx->stChnParam.u16EnType) {
    case PT_H264:
        stModParam.enVencModType = MODTYPE_H264E;
        break;
    case PT_H265:
        stModParam.enVencModType = MODTYPE_H265E;
        break;
    case PT_JPEG:
    case PT_MJPEG:
        stModParam.enVencModType = MODTYPE_JPEGE;
        break;
    default:
        return CVI_FAILURE;
    }
    printf("[MEDIA_BOOT] VENC chn=%d GetModParam type=%d begin\n",
           VencChn, stModParam.enVencModType);
    MEDIA_CHECK_RET(CVI_VENC_GetModParam(&stModParam), "CVI_VENC_GetModParam");
    printf("[MEDIA_BOOT] VENC chn=%d GetModParam done\n", VencChn);
    if (pstVecncChnCtx->stChnParam.u16EnType == PT_JPEG ||
        pstVecncChnCtx->stChnParam.u16EnType == PT_MJPEG) {
        stModParam.stJpegeModParam.enJpegeFormat = JPEGE_FORMAT_CUSTOM;
        stModParam.stJpegeModParam.JpegMarkerOrder[0] = JPEGE_MARKER_SOI;
        stModParam.stJpegeModParam.JpegMarkerOrder[1] = JPEGE_MARKER_JFIF;
        stModParam.stJpegeModParam.JpegMarkerOrder[2] = JPEGE_MARKER_DQT_MERGE;
        stModParam.stJpegeModParam.JpegMarkerOrder[3] = JPEGE_MARKER_SOF0;
        stModParam.stJpegeModParam.JpegMarkerOrder[4] = JPEGE_MARKER_DHT_MERGE;
        stModParam.stJpegeModParam.JpegMarkerOrder[5] = JPEGE_MARKER_DRI;
        stModParam.stJpegeModParam.JpegMarkerOrder[6] = JPEGE_MARKER_BUTT;
        printf("[MEDIA_BOOT] VENC chn=%d SetModParam begin\n", VencChn);
        MEDIA_CHECK_RET(CVI_VENC_SetModParam(&stModParam), "CVI_VENC_SetModParam");
        printf("[MEDIA_BOOT] VENC chn=%d SetModParam done\n", VencChn);
    }

    printf("[MEDIA_BOOT] VENC chn=%d CreateChn size=%ux%u codec=%u begin\n",
           VencChn, stAttr.stVencAttr.u32PicWidth,
           stAttr.stVencAttr.u32PicHeight, stAttr.stVencAttr.enType);
    MEDIA_CHECK_RET(CVI_VENC_CreateChn(VencChn, &stAttr), "CVI_VENC_CreateChn");
    printf("[MEDIA_BOOT] VENC chn=%d CreateChn done\n", VencChn);
    printf("[MEDIA_BOOT] VENC chn=%d GetRcParam begin\n", VencChn);
    MEDIA_CHECK_RET(CVI_VENC_GetRcParam(VencChn, &stRcParam), "CVI_VENC_GetRcParam");
    printf("[MEDIA_BOOT] VENC chn=%d GetRcParam done\n", VencChn);
    stRcParam.s32FirstFrameStartQp = pstVecncChnCtx->stRcParam.u16FirstFrmstartQp;
    stRcParam.s32InitialDelay = pstVecncChnCtx->stRcParam.u16InitialDelay;
    stRcParam.u32ThrdLv = pstVecncChnCtx->stRcParam.u16ThrdLv;
    stRcParam.s32BgDeltaQp = pstVecncChnCtx->stRcParam.u16BgDeltaQp;

    switch (pstVecncChnCtx->stChnParam.u16EnType) {
        case PT_H264: {
            if (stAttr.stRcAttr.enRcMode == VENC_RC_MODE_H264CBR) {
                stRcParam.stParamH264Cbr.bQpMapEn = CVI_FALSE;
                stRcParam.stParamH264Cbr.s32MaxReEncodeTimes = pstVecncChnCtx->stRcParam.u8MaxReEncodeTimes;
                stRcParam.stParamH264Cbr.u32MaxIprop = pstVecncChnCtx->stRcParam.u8MaxIprop;
                stRcParam.stParamH264Cbr.u32MinIprop = pstVecncChnCtx->stRcParam.u8MinIprop;
                stRcParam.stParamH264Cbr.u32MaxIQp = pstVecncChnCtx->stRcParam.u8MaxIqp;
                stRcParam.stParamH264Cbr.u32MaxQp = pstVecncChnCtx->stRcParam.u8MaxQp;
                stRcParam.stParamH264Cbr.u32MinIQp = pstVecncChnCtx->stRcParam.u8MinIqp;
                stRcParam.stParamH264Cbr.u32MinQp = pstVecncChnCtx->stRcParam.u8MinQp;
            } else if (stAttr.stRcAttr.enRcMode == VENC_RC_MODE_H264VBR) {
                stRcParam.stParamH264Vbr.bQpMapEn = CVI_FALSE;
                stRcParam.stParamH264Vbr.s32MaxReEncodeTimes = pstVecncChnCtx->stRcParam.u8MaxReEncodeTimes;
                stRcParam.stParamH264Vbr.u32MaxIprop = pstVecncChnCtx->stRcParam.u8MaxIprop;
                stRcParam.stParamH264Vbr.u32MinIprop = pstVecncChnCtx->stRcParam.u8MinIprop;
                stRcParam.stParamH264Vbr.u32MaxIQp = pstVecncChnCtx->stRcParam.u8MaxIqp;
                stRcParam.stParamH264Vbr.u32MaxQp = pstVecncChnCtx->stRcParam.u8MaxQp;
                stRcParam.stParamH264Vbr.u32MinIQp = pstVecncChnCtx->stRcParam.u8MinIqp;
                stRcParam.stParamH264Vbr.u32MinQp = pstVecncChnCtx->stRcParam.u8MinQp;
                stRcParam.stParamH264Vbr.s32ChangePos = pstVecncChnCtx->stRcParam.u8ChangePos;
            } else {
                return CVI_FAILURE;
            }
            break;
        }

        case PT_H265: {
            if (stAttr.stRcAttr.enRcMode == VENC_RC_MODE_H265CBR) {
                stRcParam.stParamH265Cbr.bQpMapEn = CVI_FALSE;
                stRcParam.stParamH265Cbr.s32MaxReEncodeTimes = pstVecncChnCtx->stRcParam.u8MaxReEncodeTimes;
                stRcParam.stParamH265Cbr.u32MaxIprop = pstVecncChnCtx->stRcParam.u8MaxIprop;
                stRcParam.stParamH265Cbr.u32MinIprop = pstVecncChnCtx->stRcParam.u8MinIprop;
                stRcParam.stParamH265Cbr.u32MaxIQp = pstVecncChnCtx->stRcParam.u8MaxIqp;
                stRcParam.stParamH265Cbr.u32MaxQp = pstVecncChnCtx->stRcParam.u8MaxQp;
                stRcParam.stParamH265Cbr.u32MinIQp =  pstVecncChnCtx->stRcParam.u8MinIqp;
                stRcParam.stParamH265Cbr.u32MinQp = pstVecncChnCtx->stRcParam.u8MinQp;
            } else if (stAttr.stRcAttr.enRcMode == VENC_RC_MODE_H265VBR) {
                stRcParam.stParamH265Vbr.bQpMapEn = CVI_FALSE;
                stRcParam.stParamH265Vbr.s32MaxReEncodeTimes = pstVecncChnCtx->stRcParam.u8MaxReEncodeTimes;
                stRcParam.stParamH265Vbr.u32MaxIprop = pstVecncChnCtx->stRcParam.u8MaxIprop;
                stRcParam.stParamH265Vbr.u32MinIprop = pstVecncChnCtx->stRcParam.u8MinIprop;
                stRcParam.stParamH265Vbr.u32MaxIQp = pstVecncChnCtx->stRcParam.u8MaxIqp;
                stRcParam.stParamH265Vbr.u32MaxQp = pstVecncChnCtx->stRcParam.u8MaxQp;
                stRcParam.stParamH265Vbr.u32MinIQp =  pstVecncChnCtx->stRcParam.u8MinIqp;
                stRcParam.stParamH265Vbr.u32MinQp = pstVecncChnCtx->stRcParam.u8MinQp;
                stRcParam.stParamH265Vbr.s32ChangePos = pstVecncChnCtx->stRcParam.u8ChangePos;
            } else {
                return CVI_FAILURE;
            }
            break;
        }

        case PT_MJPEG: {
            if (stAttr.stRcAttr.enRcMode == VENC_RC_MODE_MJPEGCBR) {
		stRcParam.stParamMjpegCbr.u32MaxQfactor = 99;
		stRcParam.stParamMjpegCbr.u32MinQfactor = 1;
            } else if (stAttr.stRcAttr.enRcMode == VENC_RC_MODE_MJPEGFIXQP) {
                break;
            } else if (stAttr.stRcAttr.enRcMode == VENC_RC_MODE_MJPEGVBR) {
		stRcParam.stParamMjpegVbr.u32MaxQfactor = pstVecncChnCtx->stRcParam.u8MaxQfactor;
		stRcParam.stParamMjpegVbr.u32MinQfactor = pstVecncChnCtx->stRcParam.u8MinQfactor;
		stRcParam.stParamMjpegVbr.s32ChangePos  = pstVecncChnCtx->stRcParam.u8ChangePos;
            } else {
                return CVI_FAILURE;
            }
            break;
        }

        case PT_JPEG: {
            // nothing
            break;
        }

        default : {
            return -1;
        }
    }

    printf("[MEDIA_BOOT] VENC chn=%d SetRcParam begin\n", VencChn);
    MEDIA_CHECK_RET(CVI_VENC_SetRcParam(VencChn, &stRcParam), "CVI_VENC_SetRcParam");
    printf("[MEDIA_BOOT] VENC chn=%d SetRcParam done\n", VencChn);

    printf("[MEDIA_BOOT] VENC chn=%d GetRefParam begin\n", VencChn);
    MEDIA_CHECK_RET(CVI_VENC_GetRefParam(VencChn, &stRefParam), "CVI_VENC_GetRefParam");
    printf("[MEDIA_BOOT] VENC chn=%d GetRefParam done\n", VencChn);
    stRefParam.bEnablePred = 0;
    stRefParam.u32Base = 0;
    stRefParam.u32Enhance = 0;
    printf("[MEDIA_BOOT] VENC chn=%d SetRefParam begin\n", VencChn);
    MEDIA_CHECK_RET(CVI_VENC_SetRefParam(VencChn, &stRefParam), "CVI_VENC_SetRefParam");
    printf("[MEDIA_BOOT] VENC chn=%d SetRefParam done\n", VencChn);

    printf("[MEDIA_BOOT] VENC chn=%d GetChnParam begin\n", VencChn);
    MEDIA_CHECK_RET(CVI_VENC_GetChnParam(VencChn, &stChnParam), "CVI_VENC_GetChnParam");
    printf("[MEDIA_BOOT] VENC chn=%d GetChnParam done\n", VencChn);
    stChnParam.stFrameRate.s32SrcFrmRate = pstVecncChnCtx->stRcParam.u8SrcFrameRate;
    stChnParam.stFrameRate.s32DstFrmRate = pstVecncChnCtx->stRcParam.u8DstFrameRate;

    printf("[MEDIA_BOOT] VENC chn=%d SetChnParam begin\n", VencChn);
    MEDIA_CHECK_RET(CVI_VENC_SetChnParam(VencChn, &stChnParam), "CVI_VENC_SetChnParam");
    printf("[MEDIA_BOOT] VENC chn=%d SetChnParam done\n", VencChn);
//ROI 暂时不设置
    printf("[MEDIA_BOOT] VENC chn=%d ROI setup begin\n", VencChn);
    MEDIA_CHECK_RET(CVI_VENC_GetRoiAttr(VencChn, 0, &stRoiAttr), "CVI_VENC_GetRoiAttr");
    stRoiAttr.bEnable = CVI_FALSE;
    stRoiAttr.bAbsQp = CVI_FALSE;
    stRoiAttr.s32Qp = -2;
    stRoiAttr.u32Index = 0;
    MEDIA_CHECK_RET(CVI_VENC_SetRoiAttr(VencChn, &stRoiAttr), "CVI_VENC_SetRoiAttr");
    printf("[MEDIA_BOOT] VENC chn=%d ROI setup done\n", VencChn);

    if (pstVecncChnCtx->stChnParam.u16EnType == PT_H265) {
#if !CONFIG_DISABLE_VENC_H265
        MEDIA_CHECK_RET(CVI_VENC_GetH265Vui(VencChn, &stH265Vui), "CVI_VENC_GetH265Vui");
        stH265Vui.stVuiTimeInfo.timing_info_present_flag = 0;
        stH265Vui.stVuiAspectRatio.aspect_ratio_info_present_flag = 0;
        stH265Vui.stVuiBitstreamRestric.bitstream_restriction_flag = 0;
        stH265Vui.stVuiVideoSignal.video_signal_type_present_flag = 0;

        MEDIA_CHECK_RET(CVI_VENC_SetH265Vui(VencChn, &stH265Vui), "CVI_VENC_SetH265Vui");
#endif
    } else if (pstVecncChnCtx->stChnParam.u16EnType == PT_H264) {
#if !CONFIG_DISABLE_VENC_H264
        MEDIA_CHECK_RET(CVI_VENC_GetH264Entropy(VencChn, &stH264EntropyEnc), "CVI_VENC_GetH264Entropy");
        stH264EntropyEnc.u32EntropyEncModeI = pstVecncChnCtx->stChnParam.u8EntropyEncModeI;
        stH264EntropyEnc.u32EntropyEncModeP = pstVecncChnCtx->stChnParam.u8EntropyEncModeP;
        MEDIA_CHECK_RET(CVI_VENC_SetH264Entropy(VencChn, &stH264EntropyEnc), "CVI_VENC_SetH264Entropy");

        MEDIA_CHECK_RET(CVI_VENC_GetH264Vui(VencChn, &stH264Vui), "CVI_VENC_GetH264Vui");
        stH264Vui.stVuiTimeInfo.timing_info_present_flag = 0;
        stH264Vui.stVuiAspectRatio.aspect_ratio_info_present_flag = 0;
        stH264Vui.stVuiBitstreamRestric.bitstream_restriction_flag = 0;
        stH264Vui.stVuiVideoSignal.video_signal_type_present_flag = 0;
        MEDIA_CHECK_RET(CVI_VENC_SetH264Vui(VencChn, &stH264Vui), "CVI_VENC_SetH264Vui");
#endif
    } else if (pstVecncChnCtx->stChnParam.u16EnType == PT_JPEG) {
        MEDIA_CHECK_RET(CVI_VENC_GetJpegParam(VencChn, &stJpegParam), "CVI_VENC_GetJpegParam");
        MEDIA_CHECK_RET(CVI_VENC_SetJpegParam(VencChn, &stJpegParam), "CVI_VENC_SetJpegParam");
    }

    if(!pstVecncChnCtx->stChnParam.bIsSBM
       && (pstVecncChnCtx->stChnParam.u8ModId == CVI_ID_VPSS
           || pstVecncChnCtx->stChnParam.u8ModId == CVI_ID_VI)) {
        stDestChn.enModId = CVI_ID_VENC;
        stDestChn.s32DevId = 0;
        stDestChn.s32ChnId = pstVecncChnCtx->stChnParam.u8VencChn;
        stSrcChn.enModId = pstVecncChnCtx->stChnParam.u8ModId;
        stSrcChn.s32DevId = pstVecncChnCtx->stChnParam.u8DevId;
        stSrcChn.s32ChnId = pstVecncChnCtx->stChnParam.u8DevChnid;
        printf("[MEDIA_BOOT] VENC chn=%d bind begin\n", VencChn);
        MEDIA_CHECK_RET(CVI_SYS_Bind(&stSrcChn, &stDestChn), "CVI_SYS_Bind err");
        printf("[MEDIA_BOOT] VENC chn=%d bind done\n", VencChn);
    }

// #if !(CONFIG_USBD_UVC)
    stRecvParam.s32RecvPicNum = -1;
    printf("[MEDIA_BOOT] VENC chn=%d StartRecvFrame begin\n", VencChn);
    MEDIA_CHECK_RET(CVI_VENC_StartRecvFrame(VencChn, &stRecvParam), "CVI_VENC_StartRecvFrame");
    printf("[MEDIA_BOOT] VENC chn=%d StartRecvFrame done\n", VencChn);
    pstVecncChnCtx->stChnParam.u8InitStatus = 1;
// #endif

    if(pstVecncChnCtx->stChnParam.bIsSBM) {
        stDestChn.enModId = CVI_ID_VENC;
        stDestChn.s32DevId = 0;
        stDestChn.s32ChnId = pstVecncChnCtx->stChnParam.u8VencChn;
        stSrcChn.enModId = pstVecncChnCtx->stChnParam.u8ModId;
        stSrcChn.s32DevId = pstVecncChnCtx->stChnParam.u8DevId;
        stSrcChn.s32ChnId = pstVecncChnCtx->stChnParam.u8DevChnid;
        MEDIA_CHECK_RET(CVI_SYS_Bind(&stSrcChn, &stDestChn), "CVI_SYS_Bind err");
    }

    // pthread_t pthreadId = 0;
    // struct sched_param param;
    // pthread_attr_t pthread_attr;

    // param.sched_priority = 35;
    // pthread_attr_init(&pthread_attr);
    // pthread_attr_setschedpolicy(&pthread_attr, SCHED_RR);
    // pthread_attr_setschedparam(&pthread_attr, &param);
    // pthread_attr_setinheritsched(&pthread_attr, PTHREAD_EXPLICIT_SCHED);
    // // pthread_attr_setstacksize(&pthread_attr, 4096);
    // int ret = pthread_create(&pthreadId, &pthread_attr, streamProc, (CVI_VOID *)&VencChn);
    // if (ret != 0) {
    //     printf("[Chn %d]pthread_create failed, ret %d\n", VencChn, ret);
    //     return ret;
    // }

    return CVI_SUCCESS;
}

int MEDIA_VIDEO_VencChnDeinit(PARAM_VENC_CFG_S *pstVencCfg, int VencChn)
{
    MMF_CHN_S stSrcChn;
    MMF_CHN_S stDestChn;
    PARAM_VENC_CHN_CFG_S *pstVecncChnCtx = NULL;

    if(!pstVencCfg) {
        return CVI_FAILURE;
    }
    if (VencChn >= pstVencCfg->s32VencChnCnt) {
        return CVI_FAILURE;
    }
    if(pstVencCfg->s32VencChnCnt == 0) {
        return CVI_SUCCESS;
    }
    pstVecncChnCtx = &pstVencCfg->pstVencChnCfg[VencChn];
    if(pstVecncChnCtx->stChnParam.u8ModId == CVI_ID_VPSS || pstVecncChnCtx->stChnParam.u8ModId == CVI_ID_VI ) {
        stDestChn.enModId = CVI_ID_VENC;
        stDestChn.s32DevId = 0;
        stDestChn.s32ChnId = pstVecncChnCtx->stChnParam.u8VencChn;
        stSrcChn.enModId = pstVecncChnCtx->stChnParam.u8ModId;
        stSrcChn.s32DevId = pstVecncChnCtx->stChnParam.u8DevId;
        stSrcChn.s32ChnId = pstVecncChnCtx->stChnParam.u8DevChnid;
        MEDIA_CHECK_RET(CVI_SYS_UnBind(&stSrcChn, &stDestChn), "CVI_SYS_UnBind err");
    }
    pstVecncChnCtx->stChnParam.u8InitStatus = 0;
    while(pstVecncChnCtx->stChnParam.u8RunStatus == 1) {
        usleep(1*1000);
    }
    MEDIA_CHECK_RET(CVI_VENC_StopRecvFrame(pstVecncChnCtx->stChnParam.u8VencChn), "CVI_VENC_StopRecvFrame");

    MEDIA_CHECK_RET(CVI_VENC_ResetChn(pstVecncChnCtx->stChnParam.u8VencChn), "CVI_VENC_ResetChn");

    MEDIA_CHECK_RET(CVI_VENC_DestroyChn(pstVecncChnCtx->stChnParam.u8VencChn), "CVI_VENC_DestroyChn");
    return CVI_SUCCESS;
}

int MEDIA_VIDEO_VencInit(PARAM_VENC_CFG_S *pstVencCfg)
{
    if(!pstVencCfg) {
        return CVI_FAILURE;
    }
    for(int i = 0 ; i < pstVencCfg->s32VencChnCnt; i++) {
        printf("[MEDIA_BOOT] VENC chn=%d init begin\n", i);
        int ret = MEDIA_VIDEO_VencChnInit(pstVencCfg,i);
        printf("[MEDIA_BOOT] VENC chn=%d init returned %d\n", i, ret);
        if (ret == MEDIA_VIDEO_RET_DEFER) {
            MEDIABUG_PRINTF("MEDIA_VIDEO_VencChnInit %d defer (VPSS not ready)\n", i);
        } else if (ret != CVI_SUCCESS) {
            MEDIABUG_PRINTF("MEDIA_VIDEO_VencChnInit %d err \n",i);
        }
    }
    g_pstVencCfg = pstVencCfg;
    _MEDIA_VIDEO_StartVencStreamDump(pstVencCfg);
    return CVI_SUCCESS;
}

static int _MEDIA_VIDEO_VencInit()
{
#if (CONFIG_APP_VENC_SUPPORT == 0)
    return CVI_SUCCESS;
#endif
    if (g_pstVencCfg != NULL) {
        return CVI_SUCCESS;
    }
    PARAM_VENC_CFG_S *pstVencCfg = PARAM_getVencCtx();
    return MEDIA_VIDEO_VencInit(pstVencCfg);
}

int MEDIA_VIDEO_VencDeInit(PARAM_VENC_CFG_S *pstVencCfg)
{
    if(!pstVencCfg) {
        return CVI_FAILURE;
    }
    _MEDIA_VIDEO_StopVencStreamDump();
    for(int i = 0 ; i < pstVencCfg->s32VencChnCnt; i++) {
        MEDIA_VIDEO_VencChnDeinit(pstVencCfg,i);
    }
    g_pstVencCfg = NULL;
    return CVI_SUCCESS;
}

static int _MEDIA_VIDEO_VencDeInit()
{
#if (CONFIG_APP_VENC_SUPPORT == 0)
    return CVI_SUCCESS;
#endif
    PARAM_VENC_CFG_S *pstVencCfg = PARAM_getVencCtx();
    return MEDIA_VIDEO_VencDeInit(pstVencCfg);
}

int MEDIA_VIDEO_VencGetStream(int VencChn,VENC_STREAM_S *pstStreamFrame,unsigned int blocktimeMs)
{
    CVI_S32 s32ret = CVI_SUCCESS;
    PARAM_VENC_CFG_S *pstVencCfg = g_pstVencCfg;
    PARAM_VENC_CHN_CFG_S *pstVecncChnCtx = NULL;
    VIDEO_FRAME_INFO_S stSrcFrame = {0};
    VENC_CHN_STATUS_S stStatus = {0};

    if(!pstVencCfg) {
        return CVI_FAILURE;
    }
    if (VencChn >= pstVencCfg->s32VencChnCnt) {
        return CVI_FAILURE;
    }
    if(pstVencCfg->pstVencChnCfg[VencChn].stChnParam.u8InitStatus == 0) {
        return CVI_FAILURE;
    }
    pstVecncChnCtx = &pstVencCfg->pstVencChnCfg[VencChn];
    pstVecncChnCtx->stChnParam.u8RunStatus = 1;

    if(pstVecncChnCtx->stChnParam.u8ModId != CVI_ID_VPSS && pstVecncChnCtx->stChnParam.u8ModId != CVI_ID_VI ) {
        MEDIA_CHECK_RET(CVI_VPSS_GetChnFrame(pstVecncChnCtx->stChnParam.u8DevId, pstVecncChnCtx->stChnParam.u8DevChnid, &stSrcFrame, 2000), "CVI_VPSS_GetChnFrame");
        s32ret = CVI_VENC_SendFrame(VencChn, &stSrcFrame, 2000);
        if(s32ret != CVI_SUCCESS) {
            MEDIABUG_PRINTF("%d CVI_VENC_SendFrame err \n",VencChn);
            goto EXIT;
        }
    }
    MEDIA_CHECK_RET(CVI_VENC_QueryStatus(VencChn, &stStatus), "CVI_VENC_QueryStatus");
    if(stStatus.u32LeftStreamFrames <= 0) {
        s32ret = CVI_FAILURE;
        goto EXIT;
    }
    /* The AliOS VENC driver allocates pstPack inside GetStream(). */
    pstStreamFrame->pstPack = NULL;
    s32ret = CVI_VENC_GetStream(VencChn, pstStreamFrame, blocktimeMs);
    if (s32ret != CVI_SUCCESS) {
        MEDIABUG_PRINTF("CVI_VENC_GetStream ret=0x%x\n", s32ret);
        pstStreamFrame->pstPack = NULL;
    }
EXIT:
    if(pstVecncChnCtx->stChnParam.u8ModId != CVI_ID_VPSS && pstVecncChnCtx->stChnParam.u8ModId != CVI_ID_VI ) {
        MEDIA_CHECK_RET(CVI_VPSS_ReleaseChnFrame(pstVecncChnCtx->stChnParam.u8DevId, pstVecncChnCtx->stChnParam.u8DevChnid, &stSrcFrame), "CVI_VPSS_ReleaseChnFrame");
    }
    pstVecncChnCtx->stChnParam.u8RunStatus = 0;
    return s32ret;
}

int MEDIA_VIDEO_VencReleaseStream(int VencChn,VENC_STREAM_S *pstStreamFrame)
{
    CVI_S32 s32ret = CVI_SUCCESS;
    PARAM_VENC_CFG_S *pstVencCfg = g_pstVencCfg;

    if(!pstVencCfg ) {
        return CVI_FAILURE;
    }
    if (VencChn >= pstVencCfg->s32VencChnCnt ) {
        return CVI_FAILURE;
    }
    if(pstVencCfg->pstVencChnCfg[VencChn].stChnParam.u8InitStatus == 0) {
        return CVI_FAILURE;
    }
    s32ret = CVI_VENC_ReleaseStream(VencChn, pstStreamFrame);
    free(pstStreamFrame->pstPack);
    pstStreamFrame->pstPack = NULL;
    return s32ret;
}

static int _MEDIA_VIDEO_OpenVencDumpFile(VENC_CHN chn, PAYLOAD_TYPE_E type)
{
    char path[64];
    const char *suffix = ".bin";

    if (type == PT_H264)
        suffix = ".h264";
    else if (type == PT_H265)
        suffix = ".h265";
    else if (type == PT_JPEG || type == PT_MJPEG)
        suffix = ".jpg";

    (void)aos_mkdir("/mnt/sd/venc");
    snprintf(path, sizeof(path), "/mnt/sd/venc/venc_chn%d%s", chn, suffix);
    return aos_open(path, O_CREAT | O_TRUNC | O_RDWR);
}

static int _MEDIA_VIDEO_WriteVencDump(int fd, const VENC_STREAM_S *stream)
{
    CVI_U32 i;

    if (fd < 0)
        return CVI_SUCCESS;

    for (i = 0; i < stream->u32PackCount; i++) {
        const VENC_PACK_S *pack = &stream->pstPack[i];
        const CVI_U8 *data;
        size_t remaining;

        if (pack->u32Offset > pack->u32Len ||
            (pack->u32Len > pack->u32Offset && !pack->pu8Addr))
            return CVI_FAILURE;

        remaining = pack->u32Len - pack->u32Offset;
        data = remaining ? pack->pu8Addr + pack->u32Offset : NULL;
        if (remaining && CVI_SYS_IonInvalidateCache(pack->u64PhyAddr,
                pack->pu8Addr, pack->u32Len) != CVI_SUCCESS)
            return CVI_FAILURE;

        while (remaining) {
            ssize_t written = aos_write(fd, data, remaining);

            if (written <= 0 || (size_t)written > remaining)
                return CVI_FAILURE;
            data += (size_t)written;
            remaining -= (size_t)written;
        }
    }

    return CVI_SUCCESS;
}

static void *_MEDIA_VIDEO_VencStreamDump(void *arg)
{
    struct venc_stream_dump_ctx *ctx = arg;
    VENC_CHN_ATTR_S attr = {0};
    VENC_CHN_STATUS_S status = {0};
    VENC_STREAM_S stream = {0};
    unsigned int retry = 0;
    unsigned int sync_count = 0;
    int fd = -1;
    char task_name[24];

    snprintf(task_name, sizeof(task_name), "venc_dump_%d", ctx->chn);
    (void)prctl(PR_SET_NAME, task_name);
    if (CVI_VENC_GetChnAttr(ctx->chn, &attr) != CVI_SUCCESS) {
        printf("[VENC_STREAM] chn=%d get attr failed\n", ctx->chn);
        return NULL;
    }

    printf("[VENC_STREAM] chn=%d type=%d output=/mnt/sd/venc/venc_chn%d\n",
        ctx->chn, attr.stVencAttr.enType, ctx->chn);
    while (!ctx->stop) {
        if (fd < 0 && retry == 0) {
            fd = _MEDIA_VIDEO_OpenVencDumpFile(ctx->chn,
                attr.stVencAttr.enType);
            if (fd < 0)
                printf("[VENC_STREAM] chn=%d SD output unavailable; draining only\n",
                    ctx->chn);
        }
        if (fd < 0)
            retry = (retry + 1) % 100;
        else
            retry = 0;

        if (CVI_VENC_QueryStatus(ctx->chn, &status) != CVI_SUCCESS ||
            status.u32LeftStreamFrames == 0) {
            usleep(10 * 1000);
            continue;
        }

        stream.pstPack = NULL;
        if (CVI_VENC_GetStream(ctx->chn, &stream, 200) != CVI_SUCCESS) {
            stream.pstPack = NULL;
            usleep(10 * 1000);
            continue;
        }

        if (_MEDIA_VIDEO_WriteVencDump(fd, &stream) != CVI_SUCCESS) {
            printf("[VENC_STREAM] chn=%d output write/cache invalidate failed\n",
                ctx->chn);
            if (fd >= 0)
                (void)aos_close(fd);
            fd = -1;
            retry = 0;
        } else if (fd >= 0 && ++sync_count >= 30) {
            if (aos_sync(fd) != 0) {
                printf("[VENC_STREAM] chn=%d sync failed\n", ctx->chn);
                (void)aos_close(fd);
                fd = -1;
                retry = 0;
            }
            sync_count = 0;
        }

        if (CVI_VENC_ReleaseStream(ctx->chn, &stream) != CVI_SUCCESS)
            printf("[VENC_STREAM] chn=%d ReleaseStream failed\n", ctx->chn);
        free(stream.pstPack);
        stream.pstPack = NULL;
    }

    if (fd >= 0) {
        (void)aos_sync(fd);
        (void)aos_close(fd);
    }
    return NULL;
}

static void _MEDIA_VIDEO_StartVencStreamDump(PARAM_VENC_CFG_S *cfg)
{
    pthread_attr_t attr;
    int i;

    if (!cfg || !cfg->pstVencChnCfg)
        return;
    (void)pthread_attr_init(&attr);
    (void)pthread_attr_setstacksize(&attr, 8192);
    for (i = 0; i < cfg->s32VencChnCnt && i < VENC_MAX_CHN_NUM; i++) {
        struct venc_stream_dump_ctx *ctx = &g_vencStreamDump[i];

        if (!cfg->pstVencChnCfg[i].stChnParam.u8InitStatus || ctx->started)
            continue;
        ctx->chn = cfg->pstVencChnCfg[i].stChnParam.u8VencChn;
        ctx->stop = 0;
        if (pthread_create(&ctx->thread, &attr,
                _MEDIA_VIDEO_VencStreamDump, ctx) != 0) {
            printf("[VENC_STREAM] chn=%d worker create failed\n", ctx->chn);
            continue;
        }
        ctx->started = 1;
    }
    (void)pthread_attr_destroy(&attr);
}

static void _MEDIA_VIDEO_StopVencStreamDump(void)
{
    int i;

    for (i = 0; i < VENC_MAX_CHN_NUM; i++) {
        struct venc_stream_dump_ctx *ctx = &g_vencStreamDump[i];

        if (!ctx->started)
            continue;
        ctx->stop = 1;
        (void)pthread_join(ctx->thread, NULL);
        ctx->started = 0;
    }
}

int MEDIA_VIDEO_VencRequstIDR(int VencChn)
{
    return CVI_VENC_RequestIDR(VencChn,0);
}
#endif /* (CONFIG_APP_VENC_SUPPORT) */

#if CONFIG_BOOT_FREQ_HIGHER
void efuse_bootFreqHigher()
{
    int ret = CVI_EFUSE_IsBootFreqHigher();

    if (ret == CVI_SUCCESS) {
        printf("Boot freq higher\n");
        return;
    }

    ret = CVI_EFUSE_BootFreqHigher();
    if (ret != CVI_SUCCESS) {
        printf("CVI_EFUSE_BootFreqHigher ret=%d\n", ret);
        return;
    }

    printf("Boot freq higher\n");
}
#endif

__attribute__((weak)) int MISC_WaitVideoStep1()
{
	printf("weak %s\n", __FUNCTION__);
	return 0;
}
static int _MEDIA_VIDEO_Step1Init()
{
    if(g_mediaVideoRunStatus == 1) {
        printf("Media_Video_Init please deinit and try again \n");
        return 0;
    }
    printf("[MEDIA_BOOT] step1 begin\n");
    MEDIA_CHECK_RET(_MEDIA_VIDEO_SysVbInit(),"MEDIA_VIDEO_SysVbInit failed");
    printf("[MEDIA_BOOT] SysVb stage done\n");
    MEDIA_CHECK_RET(_MEDIA_VIDEO_ViInit(),"MEDIA_VIDEO_ViInit failed");
    printf("[MEDIA_BOOT] VI stage done\n");
    MEDIA_CHECK_RET(_MEDIA_VIDEO_VpssInit(),"MEDIA_VIDEO_VpssInit failed");
    printf("[MEDIA_BOOT] VPSS stage done\n");
#if CONFIG_APP_VENC_SUPPORT
	MEDIA_CHECK_RET(_MEDIA_VIDEO_VencInit(),"MEDIA_VIDEO_VencInit failed");
    printf("[MEDIA_BOOT] VENC stage done\n");
#endif

#if CONFIG_APP_DUMP_FRAME
    PARAM_SYS_CFG_S *pstSysCtx = PARAM_GET_SYS_CFG();
    MMF_CHN_S stChn = {
        .s32DevId = 0,
        .s32ChnId = 0,
        .enModId = CVI_ID_VI,
    };
    if (pstSysCtx->stVIVPSSMode.aenMode[0] == VI_OFFLINE_VPSS_ONLINE) {
        stChn.enModId = CVI_ID_VPSS;
    }
    dumpFrame(&stChn, 1);
#endif
    printf("[MEDIA_BOOT] step1 done\n");
    return CVI_SUCCESS;
}

static int _MEDIA_VIDEO_Step2Init()
{
    if(g_mediaVideoRunStatus == 1) {
        printf("Media_Video_Init please deinit and try again \n");
        return 0;
    }

    MEDIA_CHECK_RET(_MEDIA_VIDEO_VoInit(),"MEDIA_VIDEO_VoInit failed");
#if (CONFIG_APP_GUI_SUPPORT == 1)
    GUI_Display_Start();
#endif

#if (CONFIG_APP_AI_SUPPORT == 1)
    APP_AiStart();
#endif
#if CONFIG_BOOT_FREQ_HIGHER
    efuse_bootFreqHigher();
#endif
    g_mediaVideoRunStatus = 1;

    // extern void vr_init();
    // vr_init();

    return CVI_SUCCESS;
}

int MEDIA_Pipeline_Start(void)
{
	MEDIA_CHECK_RET(_MEDIA_VIDEO_SysVbInit(),"_MEDIA_VIDEO_SysVbInit failed");
	MEDIA_CHECK_RET(_MEDIA_VIDEO_ViInit(),"_MEDIA_VIDEO_ViInit failed");
	MEDIA_CHECK_RET(_MEDIA_VIDEO_VpssInit(),"MEDIA_VIDEO_VpssInit failed");
#if CONFIG_APP_VENC_SUPPORT
	MEDIA_CHECK_RET(_MEDIA_VIDEO_VencInit(),"MEDIA_VIDEO_VencInit failed");
#endif

	return CVI_SUCCESS;
}

int MEDIA_VIDEO_Init()
{
    printf("[MEDIA_BOOT] MEDIA_VIDEO_Init enter\n");
    MEDIA_CHECK_RET(_MEDIA_VIDEO_Step1Init(),"_MEDIA_VIDEO_Step1Init failed");
    printf("[MEDIA_BOOT] step1 returned; wait hook begin\n");
    MISC_WaitVideoStep1();
    printf("[MEDIA_BOOT] wait hook returned; step2 begin\n");
    MEDIA_CHECK_RET(_MEDIA_VIDEO_Step2Init(),"_MEDIA_VIDEO_Step2Init failed");
    printf("[MEDIA_BOOT] MEDIA_VIDEO_Init done\n");
    return CVI_SUCCESS;
}

int MEDIA_VIDEO_Deinit()
{
    if(g_mediaVideoRunStatus == 0) {
        printf("MEDIA_VIDEO_Deinit please init and try again \n");
        return 0;
    }
#if (CONFIG_APP_GUI_SUPPORT == 1)
    GUI_Display_Stop();
#endif
#if (CONFIG_APP_AI_SUPPORT == 1)
    APP_AiStop();
#endif

#if CONFIG_APP_VENC_SUPPORT
    MEDIA_CHECK_RET(_MEDIA_VIDEO_VencDeInit(),"MEDIA_VIDEO_VencDeInit failed");
#endif

    MEDIA_CHECK_RET(_MEDIA_VIDEO_VoDeinit(),"MEDIA_VIDEO_VoDeinit failed");
#if CONFIG_APP_VPSS_SUPPORT
    MEDIA_CHECK_RET(_MEDIA_VIDEO_VpssDeinit(),"MEDIA_VIDEO_VpssDeinit failed");
#endif
    MEDIA_CHECK_RET(_MEDIA_VIDEO_ViDeInit(),"MEDIA_VIDEO_ViDeInit failed");
    MEDIA_CHECK_RET(MEDIA_VIDEO_SysVbDeinit(),"MEDIA_VIDEO_SysVbDeinit failed");
    g_mediaVideoRunStatus = 0;
    return CVI_SUCCESS;
}

/**
 * @brief  Modify frame rate ratio based in dual_switch mode
 * @note
 * @param  dstFrm0: sensor0 target frame rate
 * @param  dstFrm1: sensor1 target frame rate
 * @retval CVI_SUCCESS if switch sensor's frame rate ratio successfully
 */

/*------------------------------FOLLOWING FUNCS FOR MEDIA TEST-----------------------------------*/

/**
 * @brief  switch vpss channel's scale coefficient level
 *
 * @retval CVI_SUCCESS if vpss scale mode modified
 */
#if CONFIG_APP_VPSS_SUPPORT
int testMedia_switch_vpss_scale_mode(int32_t argc, char** argv)
{
    if (argc != 2) {
        printf("Usage: switch_vpss_scale_mode [grp] [chn] [coef_level(0~6)]\n");
        return CVI_FAILURE;
    }
    int coef_level = atoi(argv[1]);
    MEDIA_CHECK_RET(CVI_VPSS_SetChnScaleCoefLevel(0, 0, coef_level),
                    "CVI_VPSS_SetChnScaleCoefLevel Fail");
    VPSS_SCALE_COEF_E cur_level;
    CVI_VPSS_GetChnScaleCoefLevel(0, 0, &cur_level);

    printf("vpss grp %d chn %d cur_level = %d\n", 0, 0, cur_level);
    return CVI_SUCCESS;
}
#endif


void testMedia_video_Deinit(int32_t argc, char** argv)
{
    MEDIA_VIDEO_Deinit();
}

void testMedia_video_init(int32_t argc, char** argv)
{
    MEDIA_VIDEO_Init();
}

void testMedia_switch_pipeline(int32_t argc, char** argv)
{
    if (argc < 2) {
        printf("please input 0/1 chose RGB or IR\n");
        printf("testMedia_switch_pipeline 0/1 \n");
        return;
    }
    if (atoi(argv[1]) == 0 || atoi(argv[1]) == 1) {
        PARAM_setPipeline(atoi(argv[1]));
    }
}




/**
 * @brief  switch video pipeline in scene of single mipi multiplex
 * @note
 * * when sensor doesn't support resume/standby, user should restart VI for single mipi multiplex
 *
 * @retval None
 */

#if CONFIG_APP_VPSS_SUPPORT
ALIOS_CLI_CMD_REGISTER(testMedia_switch_vpss_scale_mode, testMedia_switch_vpss_scale_mode,
                       switch vpss scale coefficient level);
#endif
ALIOS_CLI_CMD_REGISTER(testMedia_video_Deinit, testMedia_video_Deinit, testMedia_video_Deinit);
ALIOS_CLI_CMD_REGISTER(testMedia_video_init, testMedia_video_init, testMedia_video_init);
ALIOS_CLI_CMD_REGISTER(testMedia_switch_pipeline, testMedia_switch_pipeline,
                       testMedia_switch_pipeline);

#if CONFIG_SENSOR_DUAL_SWITCH
void testMedia_sensor_switch(int32_t argc, char **argv)
{
    CVI_S32 snsr_type;
    CVI_U8 dev_num;
    ISP_SNS_OBJ_S *pSnsObj;

    if(argc < 2) {
        printf("please input 0/1 chose sensor switch\n");
        printf("testMedia_sensor_switch 0/1 \n");
        return ;
    }

    int sns_idx = atoi(argv[1]);
    if (sns_idx > 1 || sns_idx < 0){
        printf("input illegal\n");
        return ;
    }

    getSnsType(&snsr_type, &dev_num);
    pSnsObj = getSnsObj(snsr_type);
    if (!pSnsObj) {
        printf("pSnsObj null, %d\n", snsr_type);
        return;
    }

    if (pSnsObj->pfnSnsDualSwitch) {
        pSnsObj->pfnSnsDualSwitch(sns_idx);
    }
    else {
        printf("sns %d not support dual switch\n", snsr_type);
    }
}
ALIOS_CLI_CMD_REGISTER(testMedia_sensor_switch, testMedia_sensor_switch, testMedia_sensor_switch);
#endif

#if CONFIG_APP_DUMP_FRAME
static void dump_vi_raw(int32_t argc, char **argv)
{
	VI_PIPE ViPipe = 0;
	VI_DUMP_ATTR_S stDumpAttr = {0};
	VIDEO_FRAME_INFO_S stVideoFrame[2];
	COMPRESS_MODE_E enCompressMode = COMPRESS_MODE_NONE;
	CVI_U32 u32Count = 1;
	CVI_U32 u32Seq;

	if ((argc < 2) || (argc > 4)) {
		printf("Usage: %s <pipe> [count(1~60)] [compress_mode]\n", argv[0]);
		return;
	}

	if (argc > 1) {
		ViPipe = (VI_PIPE)atoi(argv[1]);
		if ((ViPipe < 0) || (ViPipe >= VI_MAX_PIPE_NUM)) {
			printf("Invalid pipe %d\n", ViPipe);
			return;
		}
	}
	if (argc > 2) {
		int count = atoi(argv[2]);
		if ((count <= 0) || (count > 60)) {
			printf("Invalid count %d, range is 1~60\n", count);
			return;
		}
		u32Count = (CVI_U32)count;
	}
	if (argc > 3) {
		int mode = atoi(argv[3]);
		if ((mode <= COMPRESS_MODE_NONE) || (mode >= COMPRESS_MODE_BUTT)) {
			printf("Invalid compress mode %d\n", mode);
			return;
		}
		enCompressMode = (COMPRESS_MODE_E)mode;
	}

	memset(stVideoFrame, 0, sizeof(stVideoFrame));
	stVideoFrame[0].stVFrame.enPixelFormat = PIXEL_FORMAT_RGB_BAYER_12BPP;
	stVideoFrame[1].stVFrame.enPixelFormat = PIXEL_FORMAT_RGB_BAYER_12BPP;
	stVideoFrame[0].stVFrame.enCompressMode = enCompressMode;
	stVideoFrame[1].stVFrame.enCompressMode = enCompressMode;

	stDumpAttr.bEnable = CVI_TRUE;
	stDumpAttr.u32Depth = 0;
	stDumpAttr.enDumpType = VI_DUMP_TYPE_RAW;
	if (CVI_VI_SetPipeDumpAttr(ViPipe, &stDumpAttr) != CVI_SUCCESS) {
		printf("CVI_VI_SetPipeDumpAttr fail\n");
		return;
	}

	for (u32Seq = 0; u32Seq < u32Count; ++u32Seq) {
		CVI_S32 s32FrameNum = 1;
		CVI_S32 i;

		if (CVI_VI_GetPipeFrame(ViPipe, stVideoFrame, 1000) != CVI_SUCCESS) {
			printf("CVI_VI_GetPipeFrame %u fail\n", u32Seq);
			break;
		}

		if (stVideoFrame[1].stVFrame.u64PhyAddr[0] != 0)
			s32FrameNum = 2;

		for (i = 0; i < s32FrameNum; ++i) {
			CVI_CHAR szPrefix[32];
			CVI_CHAR szBayer[10];

			getBayerName(stVideoFrame[i].stVFrame.enBayerFormat, szBayer, sizeof(szBayer));
			snprintf(szPrefix, sizeof(szPrefix), "vi_raw_%s_%s",
				 (i == 0) ? "le" : "se", szBayer);
			if (dumpVideoFrame(szPrefix, ViPipe, i, &stVideoFrame[i], u32Seq, "raw") != CVI_SUCCESS)
				printf("dump raw frame %u-%d fail\n", u32Seq, i);
		}

		if (CVI_VI_ReleasePipeFrame(ViPipe, stVideoFrame) != CVI_SUCCESS)
			printf("CVI_VI_ReleasePipeFrame fail\n");
	}

	stDumpAttr.bEnable = CVI_FALSE;
	CVI_VI_SetPipeDumpAttr(ViPipe, &stDumpAttr);
}

static void dump_vi_yuv(int32_t argc, char **argv)
{
	VI_PIPE ViPipe = 0;
	VI_CHN ViChn = 0;
	VIDEO_FRAME_INFO_S stFrameInfo;
	CVI_U32 u32Count = 1;
	CVI_U32 u32Seq;

	if ((argc < 3) || (argc > 4)) {
		printf("Usage: %s <pipe> <chn> [count(1~60)]\n", argv[0]);
		return;
	}

	if (argc > 1) {
		ViPipe = (VI_PIPE)atoi(argv[1]);
		if ((ViPipe < 0) || (ViPipe >= VI_MAX_PIPE_NUM)) {
			printf("Invalid pipe %d\n", ViPipe);
			return;
		}
	}
	if (argc > 2) {
		ViChn = (VI_CHN)atoi(argv[2]);
		if ((ViChn < 0) || (ViChn >= (VI_MAX_CHN_NUM + VI_MAX_EXT_CHN_NUM))) {
			printf("Invalid vi chn %d\n", ViChn);
			return;
		}
	}
	if (argc > 3) {
		int count = atoi(argv[3]);
		if ((count <= 0) || (count > 60)) {
			printf("Invalid count %d, range is 1~60\n", count);
			return;
		}
		u32Count = (CVI_U32)count;
	}

	for (u32Seq = 0; u32Seq < u32Count; ++u32Seq) {
		if (CVI_VI_GetChnFrame(ViPipe, ViChn, &stFrameInfo, 1000) != CVI_SUCCESS) {
			printf("CVI_VI_GetChnFrame %u fail\n", u32Seq);
			break;
		}

		if (dumpVideoFrame("vi_yuv", ViPipe, ViChn, &stFrameInfo, u32Seq, "yuv") != CVI_SUCCESS)
			printf("dump vi frame %u fail\n", u32Seq);

		if (CVI_VI_ReleaseChnFrame(ViPipe, ViChn, &stFrameInfo) != CVI_SUCCESS) {
			printf("CVI_VI_ReleaseChnFrame fail\n");
			break;
		}
	}
}

static void dump_vpss_yuv(int32_t argc, char **argv)
{
	VPSS_GRP VpssGrp = 0;
	VPSS_CHN VpssChn = 0;
	VIDEO_FRAME_INFO_S stFrameInfo;
	CVI_U32 u32Count = 1;
	CVI_U32 u32Seq;

	if ((argc < 3) || (argc > 4)) {
		printf("Usage: %s <grp> <chn> [count(1~60)]\n", argv[0]);
		return;
	}

	if (argc > 1) {
		VpssGrp = (VPSS_GRP)atoi(argv[1]);
		if ((VpssGrp < 0) || (VpssGrp >= VPSS_MAX_GRP_NUM)) {
			printf("Invalid vpss grp %d\n", VpssGrp);
			return;
		}
	}
	if (argc > 2) {
		VpssChn = (VPSS_CHN)atoi(argv[2]);
		if ((VpssChn < 0) || (VpssChn >= VPSS_MAX_CHN_NUM)) {
			printf("Invalid vpss chn %d\n", VpssChn);
			return;
		}
	}
	if (argc > 3) {
		int count = atoi(argv[3]);
		if ((count <= 0) || (count > 60)) {
			printf("Invalid count %d, range is 1~60\n", count);
			return;
		}
		u32Count = (CVI_U32)count;
	}

	for (u32Seq = 0; u32Seq < u32Count; ++u32Seq) {
		if (CVI_VPSS_GetChnFrame(VpssGrp, VpssChn, &stFrameInfo, 1000) != CVI_SUCCESS) {
			printf("CVI_VPSS_GetChnFrame %u fail\n", u32Seq);
			break;
		}

		if (dumpVideoFrame("vpss_yuv", VpssGrp, VpssChn, &stFrameInfo, u32Seq, "yuv") != CVI_SUCCESS)
			printf("dump vpss frame %u fail\n", u32Seq);

		if (CVI_VPSS_ReleaseChnFrame(VpssGrp, VpssChn, &stFrameInfo) != CVI_SUCCESS) {
			printf("CVI_VPSS_ReleaseChnFrame fail\n");
			break;
		}
	}
}

ALIOS_CLI_CMD_REGISTER(dump_vi_raw, dump_vi_raw, dump VI raw frame);
ALIOS_CLI_CMD_REGISTER(dump_vi_yuv, dump_vi_yuv, dump VI YUV frame);
ALIOS_CLI_CMD_REGISTER(dump_vpss_yuv, dump_vpss_yuv, dump VPSS YUV frame);
#endif
