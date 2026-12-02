/*
* Copyright (C) Cvitek Co., Ltd. 2019-2020. All rights reserved.
*/

#include <drv/common.h>
#include <drv/pin.h>
#include <drv/cvi_irq.h>
#include <drv/tick.h>
#include "cvi_adc.h"
#include "mmio.h"
#include <stdint.h>
#include <soc.h>
#include <csi_core.h>
#include <csi_config.h>

#define ADC_FREQ_DEFAULT 25000000
#define DEFUALT_CVI_ADC_OPERATION_TIMEOUT    1000000U   // 1 second
#define MAX_CHANNEL_NUM                      3U

/* Median + MAD filter, matching the linux cv184x saradc driver
 * (drivers/soc/cvitek/saradc/cv184x/cvi_saradc.c): 15 samples ->
 * median -> MAD outlier rejection -> mean. Enabled by default. */
#define CVI_SARADC_FILTER_NSAMP 15
#define CVI_SARADC_FILTER_K     3

#define EFUSE_ADC_TRIM_REG 0x18
#define TOP_ADC_TRIM_MASK 0xf0000000
#define TOP_ADC_TRIM_OFFSET 28
#define RTC_ADC_TRIM_MASK 0x0f000000
#define RTC_ADC_TRIM_OFFSET 24
#define EFUSE_BASE      0x03050000
#define EFUSE_FTSN0     0x100

#define TRIM	  0x34

// static void cvi_adc_all_channel_done_irq(cvi_adc_t *adc)
// {
//     unsigned long reg_base;
//     reg_base = HANDLE_REG_BASE(adc);

//     if (adc->num > 0U) {
//         // TODO: support other bit width
//         // *adc->data++ = cvi_adc_get_data(reg_base);
//         adc->num--;
//     }

//     if (adc->num == 0U) {
//         if (adc->callback) {
//             cvi_adc_dis_int_all_channel_done(reg_base);
//             adc->callback(adc, ADC_EVENT_CONVERT_COMPLETE, adc->arg);
//             adc->state.readable = 1U;
//         }
//     }
// }

#define SARADC0_BASE_ADDR (void __iomem *)0x030F0000
#define SARADC1_BASE_ADDR (void __iomem *)0x030F1000
#define SARADC2_BASE_ADDR (void __iomem *)0x030F2000
#define RTCSYS_SARADC0_BASE_ADDR (void __iomem *)0x0502C000
#define RTCSYS_SARADC1_BASE_ADDR (void __iomem *)0x0502F000

#define EFUSE_CLK_CONTROL_REG (void __iomem *)0x030020ec
#define ADC_CLK_CONTROL_REG (void __iomem *)0x030020f8
#define RTC_SYS_CLK_CONTROL_REG (void __iomem *)0x05025034


/* SARADC analog test register (offset 0x30); bit[2] = vrefsel */
#define SARADC_TEST         0x30
#define SARADC_TEST_VREFSEL (1U << 2)   // 1: use external VDD1.8A as vref
#define SARADC_TRIM_DEFAULT 0xc

/* Functional-clock gate bits, matching the linux cv184x clk driver
 * (drivers/clk/cvitek/clk-cv184x.c):
 *   clk_saradc          -> REG_CLK_EN_4 (0x030020f8) bit 29  (shared by TOP 0/1/2)
 *   clk_rtc_sys_saradc  -> RTC 0x05025034 bit 24
 *   clk_rtc_sys_saradc1 -> RTC 0x05025034 bit 29
 */
#define TOP_SARADC_CLK_BIT   (1U << 29)
#define RTC_SARADC0_CLK_BIT  (1U << 24)
#define RTC_SARADC1_CLK_BIT  (1U << 29)

/* Enable a clock gate via read-modify-write, returning the original word so the
 * caller can restore it (never a whole-word writel: these are shared registers). */
static u32 saradc_clk_enable(void __iomem *reg, u32 gate_bits)
{
    u32 orig = readl(reg);
    if ((orig & gate_bits) != gate_bits)
        writel(orig | gate_bits, reg);
    return orig;
}

/* ---- Analog pad configuration for SARADC channels ----
 * Mirror of linux io_config() (linux_5.10/drivers/soc/cvitek/saradc/cv184x/
 * cvi_saradc.c:93-191): before sampling, mux the pad to its ADC function
 * (fmux) and clear the pad's analog IO-block register. Without this the pad
 * stays at its power-on default (pull-up etc.) and the reading is wrong
 * (confirmed on dc309: IOBLK default 0x48 vs 0x0 after io_config).
 * linux channel number = chip_idx * 3 + ch_id, 1..15. */
#define CVI_PINMUX_BASE          0x03001000UL
#define CVI_PINMUX_FUNCSEL_MSK   0x7        /* these pads: bits[2:0], offset 0 */

struct cvi_adc_pad {
    u32 fmux_off;   /* FMUX_GPIO_FUNCSEL_* offset from CVI_PINMUX_BASE */
    u32 fmux_val;   /* PIN__FUNC value */
    u32 ioblk;      /* analog IO-block register address */
};

static const struct cvi_adc_pad g_cvi_saradc_pad[16] = {
    [1]  = { 0xf8, 3, 0x03001810 }, /* ADC1         */
    [2]  = { 0xf4, 3, 0x0300180C }, /* ADC2         */
    [3]  = { 0xf0, 3, 0x03001808 }, /* ADC3         */
    [4]  = { 0xec, 3, 0x03001804 }, /* PWM0_BUCK    */
    [5]  = {0x100, 3, 0x03001818 }, /* USB_VBUS_EN  */
    [6]  = { 0xfc, 3, 0x03001814 }, /* USB_ID       */
    [7]  = { 0x18, 3, 0x03001B18 }, /* IIC3_SDA     */
    [8]  = { 0x14, 3, 0x03001B14 }, /* IIC3_SCL     */
    [9]  = { 0x0c, 3, 0x03001B0C }, /* CAM_MCLK1    */
    [10] = { 0x8c, 3, 0x05027010 }, /* PWR_SEQ3     */
    [11] = { 0x84, 3, 0x05027008 }, /* PWR_SEQ1     */
    [12] = { 0x7c, 0, 0x05027000 }, /* PWR_VBAT_DET */
    [13] = { 0xa4, 0, 0x0502702C }, /* PWR_GPIO0    */
    [14] = { 0xa8, 0, 0x05027030 }, /* PWR_GPIO1    */
    [15] = { 0xac, 0, 0x05027034 }, /* PWR_GPIO2    */
};

static void cvi_adc_io_config(cvi_adc_t *adc, uint8_t ch_id)
{
    int chan = adc->dev.idx * 3 + ch_id;
    const struct cvi_adc_pad *p;
    void __iomem *fmux;
    u32 v;

    if (chan < 1 || chan > 15)
        return;

    p = &g_cvi_saradc_pad[chan];

    /* pinmux: clear funcsel bits[2:0], set the ADC function value */
    fmux = (void __iomem *)(CVI_PINMUX_BASE + p->fmux_off);
    v = readl(fmux);
    writel((v & ~CVI_PINMUX_FUNCSEL_MSK) | p->fmux_val, fmux);

    /* analog IO block: write 0 (disable pull / pure analog input) */
    writel(0, (void __iomem *)(unsigned long)p->ioblk);
}

void cvi_adc_trim(cvi_adc_t *adc)
{
    unsigned long reg_base = GET_DEV_REG_BASE(adc);
    u32 top_clk_orig, rtc_clk_orig;
    u32 adc_test;

    printf("cvi_adc_trim reg_base: 0x%lx\n", reg_base);

    // Enable the same three SARADC gates the linux driver enables in
    // platform_saradc_clk_init(): TOP (shared by SARADC0/1/2) + RTC SARADC0/1.
    // Use RMW on each shared clk-enable register; restore afterwards.
    top_clk_orig = saradc_clk_enable(ADC_CLK_CONTROL_REG, TOP_SARADC_CLK_BIT);
    rtc_clk_orig = saradc_clk_enable(RTC_SYS_CLK_CONTROL_REG,
                                     RTC_SARADC0_CLK_BIT | RTC_SARADC1_CLK_BIT);

    // Change vref to external VDD1.8A (TEST bit2) and use fixed trim 0xc for all
    // five SARADC instances, matching linux cvi_saradc_trim (CV184XSDK-1141).
    adc_test = readl(SARADC0_BASE_ADDR + SARADC_TEST) | SARADC_TEST_VREFSEL;
    writel(adc_test, SARADC0_BASE_ADDR + SARADC_TEST);
    writel(adc_test, SARADC1_BASE_ADDR + SARADC_TEST);
    writel(adc_test, SARADC2_BASE_ADDR + SARADC_TEST);
    writel(adc_test, RTCSYS_SARADC0_BASE_ADDR + SARADC_TEST);
    writel(adc_test, RTCSYS_SARADC1_BASE_ADDR + SARADC_TEST);

    writel(SARADC_TRIM_DEFAULT, SARADC0_BASE_ADDR + TRIM);
    writel(SARADC_TRIM_DEFAULT, SARADC1_BASE_ADDR + TRIM);
    writel(SARADC_TRIM_DEFAULT, SARADC2_BASE_ADDR + TRIM);
    writel(SARADC_TRIM_DEFAULT, RTCSYS_SARADC0_BASE_ADDR + TRIM);
    writel(SARADC_TRIM_DEFAULT, RTCSYS_SARADC1_BASE_ADDR + TRIM);

    printf("Writing trim: 0x%x\n", readl((void __iomem *)reg_base + TRIM) & 0xf);

    // Restore clock-enable registers to their original state.
    writel(top_clk_orig, ADC_CLK_CONTROL_REG);
    writel(rtc_clk_orig, RTC_SYS_CLK_CONTROL_REG);

    // printf("adc trim ok!\n");
}

static void cvi_adc_irqhandler(unsigned int irqn, void *args)
{
	uint8_t i;
    cvi_adc_t *adc;

    adc      = (cvi_adc_t *)args;

    adc_clear_int_flag(HANDLE_REG_BASE(adc));

	for (i=0; i<adc->num; i++)
		adc->data[i] = cvi_adc_read(adc);

    if (adc->callback) {
        adc->callback(adc, 0, adc->arg);
    }

    // cvi_adc_start(adc);
}

static cvi_error_t cvi_adc_start_intr(cvi_adc_t *adc)
{
    unsigned long reg_base = HANDLE_REG_BASE(adc);
    csi_irq_enable((uint32_t)adc->dev.irq_num);
    adc_en_int_all_channel_done(reg_base);
    adc_start(reg_base);
    return CVI_OK;
}

static cvi_error_t cvi_adc_stop_intr(cvi_adc_t *adc)
{
    unsigned long reg_base;
    cvi_error_t   ret = CVI_OK;

    reg_base = HANDLE_REG_BASE(adc);
    adc_dis_int_all_channel_done(reg_base);
    adc_stop(reg_base);

#if 0
    uint32_t timestart = csi_tick_get_ms();

    if (cvi_adc_get_work_mode(reg_base) == CVI_ADC_CONFIG0_WORK_MODE_SCAN) {

        cvi_adc_en_stop(reg_base);

        while (cvi_adc_get_idle(reg_base) != CVI_ADC_CTRL_ADC_DATA_IDLE_Msk) {
            if ((csi_tick_get_ms() - timestart) > DEFUALT_CVI_ADC_OPERATION_TIMEOUT) {
                ret = CSI_TIMEOUT;
                break;
            }
        }
    }
#endif

    return ret;
}

// cvi_error_t cvi_adc_link_dma(cvi_adc_t *adc, cvi_dma_ch_t *dma)
// {
//     return CVI_OK;
// }

cvi_error_t cvi_adc_init(cvi_adc_t *adc)
{
    unsigned long reg_base = GET_DEV_REG_BASE(adc);
    uint8_t irqn = GET_DEV_IRQ_NUM(adc);

    adc->state.writeable = 1U;
    adc->state.readable  = 1U;
    adc->state.error     = 0U;
    adc->num             = 0U;
    adc->callback        = NULL;
    adc->arg             = NULL;
    adc->data            = NULL;
    // adc->dma             = NULL;
    adc->start           = NULL;
    adc->stop            = NULL;
    adc->ch_id           = 0;

    if (reg_base)
    {
        // Enable the SARADC functional clocks and leave them on (init keeps them
        // enabled for subsequent sampling). Same gate bits as cvi_adc_trim().
        //   TOP SARADC0/1/2  REG_CLK_EN_4 (0x030020f8) bit 29
        //   RTC SARADC0/1    0x05025034 bit 24 / bit 29
        saradc_clk_enable(ADC_CLK_CONTROL_REG, TOP_SARADC_CLK_BIT);
        saradc_clk_enable(RTC_SYS_CLK_CONTROL_REG,
                          RTC_SARADC0_CLK_BIT | RTC_SARADC1_CLK_BIT);

        printf("adc init ok! reg_base: 0x%lx, bank: %d, irq_num: %d\n", reg_base, GET_DEV_IDX(adc), irqn);
        cvi_adc_sampling_time(adc, 0xf); // set smpling cycle 640ns
        return CVI_OK;
    }
    else
    {
        printf("adc init failed! reg_base: 0x%lx, bank: %d, irq_num: %d\n", reg_base, GET_DEV_IDX(adc), irqn);
        return CVI_ERROR;
    }

    return CVI_OK;
}

void cvi_adc_uninit(cvi_adc_t *adc)
{
    unsigned long reg_base = GET_DEV_REG_BASE(adc);
    adc_reset_sel_channel(reg_base, ADC_CHANNEL_SEL_CH(adc->ch_id));
    adc->ch_id = 0;
    // Avoid shutdown the channel used by linux
#if 0
    adc_stop(reg_base);
#endif
}

cvi_error_t cvi_adc_set_buffer(cvi_adc_t *adc, uint32_t *data, uint32_t num)
{
    adc->data = data;
    adc->num = num;
    return CVI_OK;
}

cvi_error_t cvi_adc_start(cvi_adc_t *adc)
{
    cvi_error_t   ret = CVI_OK;
    unsigned long reg_base = GET_DEV_REG_BASE(adc);

    do {
        /* rx buffer not full */
        if (adc->state.readable == 0U) {
            ret = CVI_BUSY;
            break;
        }

        /* last conversion existed */
        if (adc->state.writeable == 0U) {
            ret = CVI_BUSY;
            break;
        }

        adc_start(reg_base);

    } while(0);

    return ret;
}

cvi_error_t cvi_adc_start_async(cvi_adc_t *adc)
{
    cvi_error_t   ret = CVI_OK;

    do {
        if ((adc->data == NULL) || (adc->num == 0U)) {
            ret = CVI_ERROR;
            break;
        }

        /* rx buffer not full */
        if (adc->state.readable == 0U) {
            ret = CVI_BUSY;
            break;
        }

        /* last conversion existed */
        if (adc->state.writeable == 0U) {
            ret = CVI_ERROR;
            break;
        }

        if (adc->start) {
            adc->start(adc);

            // if (wj_adc_get_work_mode(adc_base) == WJ_ADC_CONFIG0_WORK_MODE_SCAN) {
            //     adc->state.writeable = 0U;
            //     adc->state.readable  = 0U;
            // }
        }
    } while (0);

    return ret;
}

cvi_error_t cvi_adc_stop(cvi_adc_t *adc)
{
    adc_stop(GET_DEV_REG_BASE(adc));

    adc->state.readable  = 1U;
    adc->state.writeable = 1U;
    adc->data = NULL;
    adc->num = 0U;

    return CVI_OK;
}

cvi_error_t cvi_adc_stop_async(cvi_adc_t *adc)
{
    cvi_error_t ret = CVI_OK;

    if (adc->stop) {
        adc->stop(adc);
        adc->state.readable  = 1U;
        adc->state.writeable = 1U;
        adc->data = NULL;
        adc->num = 0U;
    } else {
        ret = CVI_ERROR;
    }

    return ret;
}

cvi_error_t cvi_adc_channel_enable(cvi_adc_t *adc, uint8_t ch_id, bool is_enable)
{
    cvi_error_t ret = CVI_OK;

    unsigned reg_base = GET_DEV_REG_BASE(adc);

#if 0
    #if CONFIG_BOARD_CV181XC || CONFIG_BOARD_CV184X
    if (adc->dev.idx == 0 && ch_id != 1) {
        printf("invalid ch_id\n");
        return CVI_ERROR;
    }
    #endif
#endif

    // channel is used by linux
    if ((adc_get_sel_channel(reg_base) & ADC_CHANNEL_SEL_CH(ch_id))
        && (ch_id != adc->ch_id)) {
        printf("adc chip: %d, ch: %d is used!", adc->dev.idx, ch_id);
        return CVI_ERROR;
    }

    if (ch_id < 1 || ch_id > 3 || (adc->dev.idx == 1 && ch_id > 2)) {
        printf("invalid ch_id\n");
        ret = CVI_ERROR;
    } else {
        adc->ch_id = ch_id;
        if (is_enable) {
            cvi_adc_io_config(adc, ch_id);
            adc_set_sel_channel(reg_base, ADC_CHANNEL_SEL_CH(ch_id));
        } else {
            adc_reset_sel_channel(reg_base, ADC_CHANNEL_SEL_CH(ch_id));
        }
    }

    return ret;
}

// cvi_error_t cvi_adc_channel_sampling_time(cvi_adc_t *adc, uint8_t ch_id, uint16_t clock_num)
// {
//     return CVI_OK;
// }

cvi_error_t cvi_adc_sampling_time(cvi_adc_t *adc, uint16_t clock_num)
{
    if (clock_num > 0xF)
        return CVI_ERROR;

    adc_set_sample_cycle(GET_DEV_REG_BASE(adc), clock_num);
    return CVI_OK;
}

cvi_error_t cvi_adc_continue_mode(cvi_adc_t *adc, bool is_enable)
{
    return CVI_UNSUPPORTED;
}

uint32_t cvi_adc_freq_div(cvi_adc_t *adc, uint32_t div)
{
    uint32_t ret;
    unsigned long reg_base = GET_DEV_REG_BASE(adc);

    if ((div << ADC_CYC_SET_ADC_CYC_CLK_DIV_Pos) <= ADC_CYC_SET_ADC_CYC_CLK_DIV_16) {
        adc_set_clk_div(reg_base, div);
        ret = adc_get_clk_div(reg_base);
    } else {
        ret = 0U;
    }

    return ret;
}

/* Single-shot conversion: re-trigger (CTRL bit0 is rws/self-clearing, so each
 * sample needs its own trigger) -> busy-wait STATUS -> read result. Returns the
 * 12-bit value, or CVI_TIMEOUT if the conversion does not complete in time. */
static int32_t cvi_adc_read_once(cvi_adc_t *adc)
{
    unsigned long reg_base = GET_DEV_REG_BASE(adc);
    uint32_t timestart = csi_tick_get_ms();

    adc_start(reg_base);

    while (adc_get_data_ready(reg_base) == 0U) {
        if ((csi_tick_get_ms() - timestart) > DEFUALT_CVI_ADC_OPERATION_TIMEOUT) {
            return CVI_TIMEOUT;
        }
    }

    return (int32_t)adc_get_channel_data_ch(reg_base, adc->ch_id);
}

/* Median + MAD filter, ported 1:1 from the linux cv184x
 * saradc_get_val_with_filter(): sample NSAMP times, take the median, reject
 * outliers beyond K*MAD, return the mean of the survivors (fall back to the
 * median if all are rejected). Any single-sample timeout is propagated. */
static int32_t cvi_adc_read_with_filter(cvi_adc_t *adc)
{
    int32_t vals[CVI_SARADC_FILTER_NSAMP];
    int32_t tmp[CVI_SARADC_FILTER_NSAMP];
    int32_t median, mad, th;
    long sum = 0;
    int cnt = 0;
    int i;

    for (i = 0; i < CVI_SARADC_FILTER_NSAMP; i++) {
        int32_t v = cvi_adc_read_once(adc);
        if (v < 0)
            return v;
        vals[i] = v;
    }

    for (i = 0; i < CVI_SARADC_FILTER_NSAMP; i++)
        tmp[i] = vals[i];

    for (i = 1; i < CVI_SARADC_FILTER_NSAMP; i++) {
        int32_t key = tmp[i];
        int j = i - 1;

        while (j >= 0 && tmp[j] > key) {
            tmp[j + 1] = tmp[j];
            j--;
        }
        tmp[j + 1] = key;
    }

    median = tmp[CVI_SARADC_FILTER_NSAMP / 2];

    for (i = 0; i < CVI_SARADC_FILTER_NSAMP; i++) {
        int32_t d = vals[i] - median;

        if (d < 0)
            d = -d;
        tmp[i] = d;
    }

    for (i = 1; i < CVI_SARADC_FILTER_NSAMP; i++) {
        int32_t key = tmp[i];
        int j = i - 1;

        while (j >= 0 && tmp[j] > key) {
            tmp[j + 1] = tmp[j];
            j--;
        }
        tmp[j + 1] = key;
    }

    mad = tmp[CVI_SARADC_FILTER_NSAMP / 2];

    if (mad == 0)
        mad = 1;

    th = CVI_SARADC_FILTER_K * mad;

    for (i = 0; i < CVI_SARADC_FILTER_NSAMP; i++) {
        int32_t d = vals[i] - median;

        if (d < 0)
            d = -d;
        if (d <= th) {
            sum += vals[i];
            cnt++;
        }
    }

    if (cnt == 0)
        return median;

    return (int32_t)(sum / cnt);
}

int32_t cvi_adc_read(cvi_adc_t *adc)
{
    return cvi_adc_read_with_filter(adc);
}

cvi_error_t cvi_adc_get_state(cvi_adc_t *adc, cvi_state_t *state)
{
    *state = adc->state;
    return CVI_OK;
}

uint32_t cvi_adc_get_freq(cvi_adc_t *adc)
{

    uint32_t div;

    div = adc_get_clk_div(GET_DEV_REG_BASE(adc)) >> ADC_CYC_SET_ADC_CYC_CLK_DIV_Pos;

    // return soc_get_adc_freq((uint32_t)adc->dev.idx) / (2U * (div + 1U));
    // return soc_get_adc_freq((uint32_t)adc->dev.idx) / (div + 1U);
    return ADC_FREQ_DEFAULT / (div + 1U);
}

cvi_error_t cvi_adc_configure_irq(cvi_adc_t *adc, void *callback, void *arg)
{
    adc->callback = callback;
    adc->arg      = arg;
    adc->start    = cvi_adc_start_intr;
    adc->stop     = cvi_adc_stop_intr;

	if (callback)
	{
		adc_int_en(GET_DEV_REG_BASE(adc));
		request_irq((uint32_t)(adc->dev.irq_num), &cvi_adc_irqhandler, 0, "adc int", adc);
	}
	else
	{
		adc_int_dis(GET_DEV_REG_BASE(adc));
		csi_irq_disable((uint32_t)adc->dev.irq_num);
	}

    return CVI_OK;
}
