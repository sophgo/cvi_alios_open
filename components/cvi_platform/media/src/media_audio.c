#include <stddef.h>
#include <stdio.h>

#include "media_audio.h"
#include "cv181x_snd.h"
#include "cvi_type.h"
#include <aos/kernel.h>
#include <aos/cli.h>
#include <posix/timer.h>
#include "platform.h"
#include "cvi_comm_aio.h"
#include "cv181x_adc_dac.h"
#include "cvi_audio.h"



#define AUDIO_ADCL_VOL  12
#define AUDIO_ADCR_VOL  AUDIO_ADCL_VOL
#define AUDIO_DACL_VOL  32
#define AUDIO_DACR_VOL  AUDIO_DACL_VOL

#define PERIOD_FRAMES_SIZE 160

static AUDIO_DEV aiDev;
static AI_CHN aiChn;
static AUDIO_DEV aoDev;
static AI_CHN aoChn;
static int ai_channel = 1;
static int ao_channel = 1;

static void audio_set_vol(void)
{
    u32 adcl_vol;
    u32 adcr_vol;
    u32 dacl_vol;
    u32 dacr_vol;

    adcl_vol = AUDIO_ADCL_VOL;
    adcr_vol = AUDIO_ADCR_VOL;
    cv182xadc_ioctl(ACODEC_SET_ADCL_VOL, (u64)&adcl_vol);
    cv182xadc_ioctl(ACODEC_SET_ADCR_VOL, (u64)&adcr_vol);

    dacl_vol = AUDIO_DACL_VOL;
    dacr_vol = AUDIO_DACR_VOL;
    cv182xdac_ioctl(ACODEC_SET_DACL_VOL, (u64)&dacl_vol);
    cv182xdac_ioctl(ACODEC_SET_DACR_VOL, (u64)&dacr_vol);
    printf("alios media audio set adc vol %d, dac vol %d\n", AUDIO_ADCL_VOL, AUDIO_DACL_VOL);
}

static void _Snd_DriverRegister()
{
    snd_card_register(NULL);
}

static void _Snd_DriverUnRegister()
{
    snd_card_unregister(NULL);
}

static void audio_capture_init(void)
{
	int ret = 0;
	AIO_ATTR_S ai_attr;
#ifdef CVI_AUDIO_3A_ENABLE
	AI_TALKVQE_CONFIG_S  stVqeConfig;
#endif
	ai_attr.enSamplerate = AUDIO_FREQ;
	ai_attr.enBitwidth = AUDIO_BIT_WIDTH_16;
	ai_attr.enSoundmode =  (ai_channel == 1 ? AUDIO_SOUND_MODE_MONO : AUDIO_SOUND_MODE_STEREO);
	ai_attr.u32FrmNum = 4;
	ai_attr.u32PtNumPerFrm = PERIOD_FRAMES_SIZE;
	ai_attr.u32ChnCnt = 1;
#ifdef CVI_AUDIO_3A_ENABLE
	stVqeConfig.para_client_config = 0;
	stVqeConfig.u32OpenMask = AI_TALKVQE_MASK_AEC | AI_TALKVQE_MASK_AGC | AI_TALKVQE_MASK_ANR;
	stVqeConfig.s32WorkSampleRate = ai_attr.enSamplerate;
	stVqeConfig.s32RevMask = 0;
	stVqeConfig.para_notch_freq = 0;
	/* AEC */
	stVqeConfig.stAecCfg.para_aec_filter_len = 13;
	stVqeConfig.stAecCfg.para_aes_std_thrd = 37;
	stVqeConfig.stAecCfg.para_aes_supp_coeff = 60;
	/* ANR */
	stVqeConfig.stAnrCfg.para_nr_snr_coeff = 15;
	stVqeConfig.stAnrCfg.para_nr_init_sile_time = 0;

	/* AGC */
	stVqeConfig.stAgcCfg.para_agc_max_gain = 0;
	stVqeConfig.stAgcCfg.para_agc_target_high = 2;
	stVqeConfig.stAgcCfg.para_agc_target_low = 72;
	stVqeConfig.stAgcCfg.para_agc_vad_ena = 0;

	stVqeConfig.stAecDelayCfg.para_aec_init_filter_len = 2;
	stVqeConfig.stAecDelayCfg.para_dg_target = 1;
	stVqeConfig.stAecDelayCfg.para_delay_sample = 1;
#endif

	ret = CVI_AI_SetPubAttr(aiDev, &ai_attr);
	if (ret != CVI_SUCCESS) {
		printf("%s: CVI_AI_SetPubAttr error ret = %d\n", __func__, ret);
	}
#ifdef CVI_AUDIO_3A_ENABLE
	ret = CVI_AI_SetTalkVqeAttr(aiDev, aiChn, 0, 0, &stVqeConfig);
	if (ret != CVI_SUCCESS) {
		printf("%s: CVI_AI_SetTalkVqeAttr error ret = %d\n", __func__, ret);
	}
#endif
	ret = CVI_AI_Enable(aiDev);
	if (ret != CVI_SUCCESS) {
		printf("%s: CVI_AI_Enable error ret = %d\n", __func__, ret);
	}
#ifdef CVI_AUDIO_3A_ENABLE
	ret = CVI_AI_EnableVqe(aiDev, aiChn);
	if (ret != CVI_SUCCESS) {
		printf("%s: CVI_AI_EnableVqe error ret = %d\n", __func__, ret);
	}
#endif
	ret = CVI_AI_EnableChn(aiDev, aiChn);
	if (ret != CVI_SUCCESS) {
		printf("%s: CVI_AI_EnableChn error ret = %d\n", __func__, ret);
	}
}

static void audio_play_init(void)
{
	int ret = 0;
	AIO_ATTR_S ao_attr;

	ao_attr.enSamplerate = AUDIO_FREQ;
	ao_attr.enBitwidth = AUDIO_BIT_WIDTH_16;
	ao_attr.enSoundmode = (ao_channel == 1 ? AUDIO_SOUND_MODE_MONO : AUDIO_SOUND_MODE_STEREO);
	ao_attr.u32FrmNum = 4;
	ao_attr.u32PtNumPerFrm = PERIOD_FRAMES_SIZE;
	ao_attr.u32ChnCnt = 1;


	ret = CVI_AO_SetPubAttr(aoDev, &ao_attr);
	if (ret != CVI_SUCCESS) {
		printf("%s: CVI_AO_SetPubAttr error ret = %d\n", __func__, ret);
	}
	ret = CVI_AO_Enable(aoDev);
	if (ret != CVI_SUCCESS) {
		printf("%s: CVI_AO_Enable error ret = %d\n", __func__, ret);
	}
	ret = CVI_AO_EnableChn(aoDev, aoChn);
	if (ret != CVI_SUCCESS) {
		printf("%s: CVI_AO_EnableChn error ret = %d\n", __func__, ret);
	}
}

int MEDIA_AUDIO_PcmRead(unsigned char *buf)
{
	AUDIO_FRAME_S stFrm;
	AEC_FRAME_S stAecFrm;
	int ret = 0;

	ret = CVI_AI_GetFrame(aiDev, aiChn, &stFrm, &stAecFrm, 1000);
	if (ret != CVI_SUCCESS) {
		printf("%s fail, ret:%d\n", __func__, ret);
	}

	ret = stFrm.u32Len * ai_channel * 2;
	memcpy(buf, stFrm.u64VirAddr[0], ret);

	return ret;
}

int MEDIA_AUDIO_PcmWrite(const unsigned char *buf, int len)
{
	AUDIO_FRAME_S stData;
	int ret = 0;

	stData.enBitwidth = AUDIO_BIT_WIDTH_16;
	stData.enSoundmode =  (ao_channel == 1 ? AUDIO_SOUND_MODE_MONO : AUDIO_SOUND_MODE_STEREO);
	stData.u64VirAddr[0] = (CVI_U8 *)buf;
	stData.u32Len = len / ao_channel / 2;
	ret = CVI_AO_SendFrame(aoDev, aoChn, &stData, 1000);
	if (ret != CVI_SUCCESS) {
		printf("%s fail, ret:%d\n", __func__, ret);
	}

	return PERIOD_FRAMES_SIZE;
}

int MEDIA_AUDIO_GetPcmLen(enum MEDIA_PCM_TYPE type)
{
	if (type == MEDIA_PCM_TYPE_MIC)
		return PERIOD_FRAMES_SIZE * ai_channel * 2;
	else
		return PERIOD_FRAMES_SIZE * ao_channel * 2;
}

int MEDIA_AUDIO_AlgoIsEnable(void)
{
#ifdef CVI_AUDIO_3A_ENABLE
	return 1;
#else
	return 0;
#endif
}

void *MEDIA_AUDIO_AlgoHandle(void)
{
	printf("not support, it's unused for app\n");
	return NULL;
}

int MEDIA_AUDIO_Open()
{
   audio_capture_init();
   audio_play_init();
   printf("%s open AI and AO devices\n", __func__);
	return 0;
}

int MEDIA_AUDIO_Close()
{
	int ret = 0;

#ifdef CVI_AUDIO_3A_ENABLE
	ret = CVI_AI_DisableVqe(aiDev, aiChn);
	if (ret != CVI_SUCCESS) {
		printf("%s: CVI_AI_EnableVqe error ret = %d\n", __func__, ret);
	}
#endif
	ret = CVI_AI_DisableChn(aiDev, aiChn);
	if (ret != CVI_SUCCESS) {
		printf("%s: CVI_AI_DisableChn error ret = %d\n", __func__, ret);
	}
	ret = CVI_AI_Disable(aiDev);
	if (ret != CVI_SUCCESS) {
		printf("%s: CVI_AI_Disable error ret = %d\n", __func__, ret);
	}
	ret =  CVI_AO_DisableChn(aoDev, aoChn);
	if (ret != CVI_SUCCESS) {
		printf("%s: CVI_AO_DisableChn error ret = %d\n", __func__, ret);
	}
	ret = CVI_AO_Disable(aoDev);
	if (ret != CVI_SUCCESS) {
		printf("%s: CVI_AO_Disable error ret = %d\n", __func__, ret);
	}
    printf("%s close AI and AO devices\n", __func__);
	return 0;
}


int MEDIA_AUDIO_Init()
{
    _Snd_DriverRegister();
    PLATFORM_SpkMute(1);
	audio_set_vol();
    printf("alios audio init success\n");
	return 0;
}

int MEDIA_AUDIO_DeInit()
{
    PLATFORM_SpkMute(0);
    printf("alios audio deinit success\n");
    _Snd_DriverUnRegister();
	return 0;
}

static volatile int g_loopback_running = 0;

typedef struct {
	AUDIO_SAMPLE_RATE_E enSampleRate;
	AUDIO_SOUND_MODE_E enSoundmode;
	int s32Duration;
} loopback_param_t;

static AUDIO_SAMPLE_RATE_E parse_sample_rate(int rate)
{
	switch (rate) {
	case 8000:
		return AUDIO_SAMPLE_RATE_8000;
	case 11025:
		return AUDIO_SAMPLE_RATE_11025;
	case 16000:
		return AUDIO_SAMPLE_RATE_16000;
	case 22050:
		return AUDIO_SAMPLE_RATE_22050;
	case 24000:
		return AUDIO_SAMPLE_RATE_24000;
	case 32000:
		return AUDIO_SAMPLE_RATE_32000;
	case 44100:
		return AUDIO_SAMPLE_RATE_44100;
	case 48000:
		return AUDIO_SAMPLE_RATE_48000;
	default:
		return AUDIO_SAMPLE_RATE_BUTT;
	}
}

static void audio_loopback_thread(void *arg)
{
	loopback_param_t *pstParam = (loopback_param_t *)arg;
	CVI_S32 s32Ret;
	AUDIO_DEV AiDev = 0;
	AI_CHN AiChn = 0;
	AUDIO_DEV AoDev = 0;
	AO_CHN AoChn = 0;
	AIO_ATTR_S stAioAttr;
	AUDIO_FRAME_S stFrame;
	AEC_FRAME_S stAecFrm;
	struct timespec tsStart, tsNow;

	s32Ret = CVI_AUDIO_INIT();
	if (s32Ret != CVI_SUCCESS) {
		printf("[audio_loopback] CVI_AUDIO_INIT failed with %#x!\n", s32Ret);
		goto LB_EXIT;
	}

	memset(&stAioAttr, 0, sizeof(AIO_ATTR_S));
	stAioAttr.enSamplerate = pstParam->enSampleRate;
	stAioAttr.enBitwidth = AUDIO_BIT_WIDTH_16;
	stAioAttr.enWorkmode = AIO_MODE_I2S_MASTER;
	stAioAttr.enSoundmode = pstParam->enSoundmode;
	stAioAttr.u32EXFlag = 0;
	stAioAttr.u32PtNumPerFrm = 320;
	stAioAttr.u32FrmNum = 5;
	stAioAttr.u32ChnCnt = 1;
	stAioAttr.u32ClkSel = 0;
	stAioAttr.enI2sType = AIO_I2STYPE_INNERCODEC;

	s32Ret = CVI_AI_SetPubAttr(AiDev, &stAioAttr);
	if (s32Ret != CVI_SUCCESS) {
		printf("[audio_loopback] CVI_AI_SetPubAttr failed with %#x!\n", s32Ret);
		goto LB_DEINIT;
	}

	s32Ret = CVI_AI_Enable(AiDev);
	if (s32Ret != CVI_SUCCESS) {
		printf("[audio_loopback] CVI_AI_Enable failed with %#x!\n", s32Ret);
		goto LB_DEINIT;
	}

	s32Ret = CVI_AI_EnableChn(AiDev, AiChn);
	if (s32Ret != CVI_SUCCESS) {
		printf("[audio_loopback] CVI_AI_EnableChn failed with %#x!\n", s32Ret);
		goto LB_DISABLE_AI;
	}

	s32Ret = CVI_AO_SetPubAttr(AoDev, &stAioAttr);
	if (s32Ret != CVI_SUCCESS) {
		printf("[audio_loopback] CVI_AO_SetPubAttr failed with %#x!\n", s32Ret);
		goto LB_DISABLE_AI_CHN;
	}

	s32Ret = CVI_AO_Enable(AoDev);
	if (s32Ret != CVI_SUCCESS) {
		printf("[audio_loopback] CVI_AO_Enable failed with %#x!\n", s32Ret);
		goto LB_DISABLE_AI;
	}

	s32Ret = CVI_AO_EnableChn(AoDev, AoChn);
	if (s32Ret != CVI_SUCCESS) {
		printf("[audio_loopback] CVI_AO_EnableChn failed with %#x!\n", s32Ret);
		goto LB_DISABLE_AO;
	}

	PLATFORM_SpkMute(1);

	printf("[audio_loopback] started: sr=%d, ch=%d, duration=%d\n",
	       stAioAttr.enSamplerate,
	       pstParam->enSoundmode == AUDIO_SOUND_MODE_MONO ? 1 : 2,
	       pstParam->s32Duration);

	clock_gettime(CLOCK_MONOTONIC, &tsStart);

	while (g_loopback_running) {
		memset(&stAecFrm, 0, sizeof(AEC_FRAME_S));

		s32Ret = CVI_AI_GetFrame(AiDev, AiChn, &stFrame, &stAecFrm, -1);
		if (s32Ret != CVI_SUCCESS) {
			printf("[audio_loopback] CVI_AI_GetFrame failed with %#x\n", s32Ret);
			continue;
		}

		if (stFrame.u32Len == 0) {
			continue;
		}

		s32Ret = CVI_AO_SendFrame(AoDev, AoChn, &stFrame, 1000);
		if (s32Ret != CVI_SUCCESS) {
			printf("[audio_loopback] CVI_AO_SendFrame failed with %#x\n", s32Ret);
		}

		s32Ret = CVI_AI_ReleaseFrame(AiDev, AiChn, &stFrame, &stAecFrm);
		if (s32Ret != CVI_SUCCESS) {
			printf("[audio_loopback] CVI_AI_ReleaseFrame failed with %#x\n", s32Ret);
		}

		if (pstParam->s32Duration > 0) {
			clock_gettime(CLOCK_MONOTONIC, &tsNow);
			if ((tsNow.tv_sec - tsStart.tv_sec) >= pstParam->s32Duration) {
				printf("[audio_loopback] duration reached, stopping\n");
				break;
			}
		}
	}

	CVI_AO_DisableChn(AoDev, AoChn);
LB_DISABLE_AO:
	CVI_AO_Disable(AoDev);
LB_DISABLE_AI_CHN:
	CVI_AI_DisableChn(AiDev, AiChn);
LB_DISABLE_AI:
	CVI_AI_Disable(AiDev);
LB_DEINIT:
	CVI_AUDIO_DEINIT();
LB_EXIT:
	PLATFORM_SpkMute(0);
	g_loopback_running = 0;
	printf("[audio_loopback] stopped\n");
}

static void audio_loopback_cmd(int32_t argc, char **argv)
{
	if (argc < 2) {
		printf("usage:\n");
		printf("  %s 1 [sample_rate] [channels] [duration]\n", argv[0]);
		printf("  %s 0\n", argv[0]);
		printf("  sample_rate: 8000/16000/48000 (default 16000)\n");
		printf("  channels: 1=mono, 2=stereo (default 1)\n");
		printf("  duration: seconds, 0=infinite (default 0)\n");
		return;
	}

	if (strcmp(argv[1], "0") == 0) {
		if (!g_loopback_running) {
			printf("[audio_loopback] not running\n");
			return;
		}
		g_loopback_running = 0;
		printf("[audio_loopback] stopping...\n");
		return;
	}

	if (strcmp(argv[1], "1") == 0) {
		if (g_loopback_running) {
			printf("[audio_loopback] already running\n");
			return;
		}

		int sample_rate = 16000;
		int channels = 1;
		int duration = 0;

		if (argc >= 3)
			sample_rate = atoi(argv[2]);
		if (argc >= 4)
			channels = atoi(argv[3]);
		if (argc >= 5)
			duration = atoi(argv[4]);

		AUDIO_SAMPLE_RATE_E enSampleRate = parse_sample_rate(sample_rate);
		if (enSampleRate == AUDIO_SAMPLE_RATE_BUTT) {
			printf("[audio_loopback] unsupported sample rate %d\n", sample_rate);
			return;
		}

		AUDIO_SOUND_MODE_E enSoundmode;
		if (channels == 1)
			enSoundmode = AUDIO_SOUND_MODE_MONO;
		else if (channels == 2)
			enSoundmode = AUDIO_SOUND_MODE_STEREO;
		else {
			printf("[audio_loopback] unsupported channels %d (1 or 2)\n", channels);
			return;
		}

		static loopback_param_t stParam;
		stParam.enSampleRate = enSampleRate;
		stParam.enSoundmode = enSoundmode;
		stParam.s32Duration = duration;

		g_loopback_running = 1;
		aos_task_new("audio_loopback", audio_loopback_thread, &stParam, 8192);
		return;
	}

	printf("[audio_loopback] invalid argument '%s'\n", argv[1]);
}

ALIOS_CLI_CMD_REGISTER(audio_loopback_cmd, audio_loopback, audio loopback test);