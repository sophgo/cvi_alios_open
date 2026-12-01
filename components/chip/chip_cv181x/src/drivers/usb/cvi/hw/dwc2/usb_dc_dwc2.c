/*
 * Copyright (c) 2022, sakumisu
 * Copyright (c) 2022, cvitek
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <aos/kernel.h>
#include "usbd_core.h"
#include "usb_dwc2_reg.h"
#include <drv/cvi_irq.h>
#include <mmio.h>
#include "debug/dbg.h"

#include "usbd_uvc.h"

// clang-format off
#if defined ( __CC_ARM )
#ifndef   __UNALIGNED_UINT32_WRITE
  #define __UNALIGNED_UINT32_WRITE(addr, val)    ((*((__packed uint32_t *)(addr))) = (val))
#endif
#ifndef   __UNALIGNED_UINT32_READ
  #define __UNALIGNED_UINT32_READ(addr)          (*((const __packed uint32_t *)(addr)))
#endif
#elif defined (__ARMCC_VERSION) && (__ARMCC_VERSION >= 6010050)
#ifndef   __UNALIGNED_UINT32_WRITE
  #pragma clang diagnostic push
  #pragma clang diagnostic ignored "-Wpacked"
/*lint -esym(9058, T_UINT32_WRITE)*/ /* disable MISRA 2012 Rule 2.4 for T_UINT32_WRITE */
  __PACKED_STRUCT T_UINT32_WRITE { uint32_t v; };
  #pragma clang diagnostic pop
  #define __UNALIGNED_UINT32_WRITE(addr, val)    (void)((((struct T_UINT32_WRITE *)(void *)(addr))->v) = (val))
#endif
#ifndef   __UNALIGNED_UINT32_READ
  #pragma clang diagnostic push
  #pragma clang diagnostic ignored "-Wpacked"
/*lint -esym(9058, T_UINT32_READ)*/ /* disable MISRA 2012 Rule 2.4 for T_UINT32_READ */
  __PACKED_STRUCT T_UINT32_READ { uint32_t v; };
  #pragma clang diagnostic pop
  #define __UNALIGNED_UINT32_READ(addr)          (((const struct T_UINT32_READ *)(const void *)(addr))->v)
#endif
#elif defined ( __GNUC__ )
#ifndef   __UNALIGNED_UINT32_WRITE
  #pragma GCC diagnostic push
  #pragma GCC diagnostic ignored "-Wpacked"
  #pragma GCC diagnostic ignored "-Wattributes"
  __PACKED_STRUCT T_UINT32_WRITE { uint32_t v; };
  #pragma GCC diagnostic pop
  #define __UNALIGNED_UINT32_WRITE(addr, val)    (void)((((struct T_UINT32_WRITE *)(void *)(addr))->v) = (val))
#endif
#ifndef   __UNALIGNED_UINT32_READ
  #pragma GCC diagnostic push
  #pragma GCC diagnostic ignored "-Wpacked"
  #pragma GCC diagnostic ignored "-Wattributes"
  __PACKED_STRUCT T_UINT32_READ { uint32_t v; };
  #pragma GCC diagnostic pop
  #define __UNALIGNED_UINT32_READ(addr)          (((const struct T_UINT32_READ *)(const void *)(addr))->v)
#endif
#endif
// clang-format on

#define FS_PORT 0
#define HS_PORT 1
#define OFF 0
#define ON  1

int fifo_dma_mode = OFF;

#ifndef USB_BASE
#define USB_BASE (0x04340000UL)
#endif

#ifndef CONFIG_USB_DWC2_PORT
#error "please select CONFIG_USB_DWC2_PORT with FS_PORT or HS_PORT"
#endif

#if CONFIG_USB_DWC2_PORT == FS_PORT

#define USB_RAM_SIZE 1280 /* define with minimum value*/

/*FIFO sizes in bytes (total available memory for FIFOs is 1.25KB )*/
#ifndef CONFIG_USB_DWC2_RX_FIFO_SIZE
#define CONFIG_USB_DWC2_RX_FIFO_SIZE (512)
#endif

#ifndef CONFIG_USB_DWC2_TX0_FIFO_SIZE
#define CONFIG_USB_DWC2_TX0_FIFO_SIZE (64)
#endif

#ifndef CONFIG_USB_DWC2_TX1_FIFO_SIZE
#define CONFIG_USB_DWC2_TX1_FIFO_SIZE (128)
#endif

#ifndef CONFIG_USB_DWC2_TX2_FIFO_SIZE
#define CONFIG_USB_DWC2_TX2_FIFO_SIZE (128)
#endif

#ifndef CONFIG_USB_DWC2_TX3_FIFO_SIZE
#define CONFIG_USB_DWC2_TX3_FIFO_SIZE (128)
#endif

#ifndef CONFIG_USB_DWC2_TX4_FIFO_SIZE
#define CONFIG_USB_DWC2_TX4_FIFO_SIZE (128)
#endif

#ifndef CONFIG_USB_DWC2_TX5_FIFO_SIZE
#define CONFIG_USB_DWC2_TX5_FIFO_SIZE (128)
#endif

#ifndef USB_NUM_BIDIR_ENDPOINTS
#define USB_NUM_BIDIR_ENDPOINTS 4 /* define with minimum value*/
#endif

#else

#define USB_RAM_SIZE 4096 /* define with minimum value*/

// #if CONFIG_USB_BULK_UVC
// #define CONFIG_USB_DWC2_TX0_FIFO_SIZE (1024)
// #define CONFIG_USB_DWC2_TX1_FIFO_SIZE (2048)
// #endif


#if (USBD_UVC_NUM > 1)
#define CONFIG_USB_DWC2_TX1_FIFO_SIZE (2048)
#define CONFIG_USB_DWC2_TX2_FIFO_SIZE (2048)
#define CONFIG_USB_DWC2_TX3_FIFO_SIZE (2048)
#endif

/*FIFO sizes in bytes (total available memory for FIFOs is 4KB )*/
#ifndef CONFIG_USB_DWC2_RX_FIFO_SIZE
#define CONFIG_USB_DWC2_RX_FIFO_SIZE (1024)
#endif

#ifndef CONFIG_USB_DWC2_TX0_FIFO_SIZE
#define CONFIG_USB_DWC2_TX0_FIFO_SIZE (256)
#endif

#ifndef CONFIG_USB_DWC2_TX1_FIFO_SIZE
#define CONFIG_USB_DWC2_TX1_FIFO_SIZE (3072)
#endif

#ifndef CONFIG_USB_DWC2_TX2_FIFO_SIZE
#define CONFIG_USB_DWC2_TX2_FIFO_SIZE (2048)
#endif

#ifndef CONFIG_USB_DWC2_TX3_FIFO_SIZE
#define CONFIG_USB_DWC2_TX3_FIFO_SIZE (512)
#endif

#ifndef CONFIG_USB_DWC2_TX4_FIFO_SIZE
#if (CONFIG_USBD_UVC && CONFIG_USBD_CDC_RNDIS)
#define CONFIG_USB_DWC2_TX4_FIFO_SIZE (3072)
#else
#define CONFIG_USB_DWC2_TX4_FIFO_SIZE (256)
#endif
#endif

#ifndef CONFIG_USB_DWC2_TX5_FIFO_SIZE
#define CONFIG_USB_DWC2_TX5_FIFO_SIZE (256)
#endif

#ifndef CONFIG_USB_DWC2_TX6_FIFO_SIZE
#define CONFIG_USB_DWC2_TX6_FIFO_SIZE (256)
#endif

#ifndef USB_NUM_BIDIR_ENDPOINTS
#define USB_NUM_BIDIR_ENDPOINTS 7 /* define with minimum value*/
#endif

#endif

#define USB_OTG_GLB      ((USB_OTG_GlobalTypeDef *)(USB_BASE))
#define USB_OTG_DEV      ((USB_OTG_DeviceTypeDef *)(USB_BASE + USB_OTG_DEVICE_BASE))
#define USB_OTG_PCGCCTL  *(__IO uint32_t *)((uint32_t)USB_BASE + USB_OTG_PCGCCTL_BASE)
#define USB_OTG_INEP(i)  ((USB_OTG_INEndpointTypeDef *)(USB_BASE + USB_OTG_IN_ENDPOINT_BASE + ((i)*USB_OTG_EP_REG_SIZE)))
#define USB_OTG_OUTEP(i) ((USB_OTG_OUTEndpointTypeDef *)(USB_BASE + USB_OTG_OUT_ENDPOINT_BASE + ((i)*USB_OTG_EP_REG_SIZE)))

#define USB_OTG_FIFO(i)  *(__IO uint32_t *)(USB_BASE + USB_OTG_FIFO_BASE + ((i)*USB_OTG_FIFO_SIZE))
#define roundup(x, y) (                                 \
{                                                       \
        const typeof(y) __y = y;                        \
        (((x) + (__y - 1)) / __y) * __y;                \
}                                                       \
)

#define EP_WRITE_BUFFER_SIZE    3072

static uint32_t SystemCoreClock = 300000000U;

USB_NOCACHE_RAM_SECTION USB_MEM_ALIGNX uint8_t read_buffer[3072];
USB_NOCACHE_RAM_SECTION USB_MEM_ALIGNX uint8_t ep_write_buffer[EP_WRITE_BUFFER_SIZE];

/* Endpoint state */
struct dwc2_ep_state {
    uint16_t ep_mps;    /* Endpoint max packet size */
    uint8_t ep_type;    /* Endpoint type */
    uint8_t ep_stalled; /* Endpoint stall flag */
    uint8_t ep_enable;  /* Endpoint enable */
    uint8_t ep_busy;    /* Endpoint busy */
    uint8_t ep_interval;
    uint8_t *xfer_buf;
    uint32_t xfer_len;
    uint32_t actual_xfer_len;
    volatile uint8_t epdisd_seen;/* ISR consumed EPDISD for a thread-side close/reset */
    volatile uint8_t thread_disable; /* thread-side disable in progress: ISR must not
                                      * complete/re-arm this endpoint                  */
};

/* Driver state */
struct dwc2_udc {
    __attribute__((aligned(CONFIG_USB_ALIGN_SIZE))) struct usb_setup_packet setup;
    __attribute__((aligned(CONFIG_USB_ALIGN_SIZE))) struct dwc2_ep_state in_ep[USB_NUM_BIDIR_ENDPOINTS];  /*!< IN endpoint parameters*/
    struct dwc2_ep_state out_ep[USB_NUM_BIDIR_ENDPOINTS]; /*!< OUT endpoint parameters */
} g_dwc2_udc;

/* Event counters for stall diagnosis (ISR increments, thread reads). */
volatile uint32_t g_dwc2_iso_in_incomp_cnt = 0;   /* GINTSTS.IISOIXFR incomplete ISO IN            */
volatile uint32_t g_dwc2_iso_in_stale_flush_cnt = 0; /* ISO IN armed with stale data left in its TxFIFO
                                                      * -> FIFO flushed first (see usbd_ep_start_write) */
volatile uint32_t g_dwc2_usbrst_cnt = 0;          /* GINTSTS.USBRST  bus reset                       */
volatile uint32_t g_dwc2_usbsusp_cnt = 0;         /* GINTSTS.USBSUSP bus suspend                     */
volatile uint32_t g_dwc2_wkup_cnt = 0;            /* GINTSTS.WKUINT  resume/remote wakeup            */

#if(CONFIG_USB_HS_FS_ADAPT == 1)
static void (*usb_dc_enum_cb)(void);
#endif
void USBD_IRQHandler(void);

void usbd_dump_reg_info()
{
    uint32_t ep_idx = 2;
    aos_debug_printf("doepctl:%08x\n", USB_OTG_OUTEP(ep_idx)->DOEPCTL);
    aos_debug_printf("ods:%08x ids:%08x sp:%08x\n",USB_OTG_OUTEP(ep_idx)->DOEPTSIZ,USB_OTG_OUTEP(3)->DOEPTSIZ,USB_OTG_GLB->GRXSTSR);
     aos_debug_printf("GINTSTS :%08x \r\n",USB_OTG_GLB->GINTSTS);

    // aos_debug_printf("rx fifo info:%08x\n", USB_OTG_GLB->GRXSTSP);
}

static inline int dwc2_reset(void)
{
    uint32_t count = 0U;

    /* Wait for AHB master IDLE state. */
    do {
        udelay(10);
        if (++count > 100000U) {
            aos_debug_printf("ahb master idle failed!\n");
            return -1;
        }
    } while ((USB_OTG_GLB->GRSTCTL & USB_OTG_GRSTCTL_AHBIDL) == 0U);

    /* Core Soft Reset */
    count = 0U;
   // aos_debug_printf("USB_OTG_GLB->GRSTCTL:%08x\n", USB_OTG_GLB->GRSTCTL);
    USB_OTG_GLB->GRSTCTL |= USB_OTG_GRSTCTL_CSRST;

    do {
        udelay(1);
        if (++count > 10000U) {
            aos_debug_printf("core soft reset failed!\n");
            return -1;
        }
    } while ((USB_OTG_GLB->GRSTCTL & USB_OTG_GRSTCTL_CSRSTDONE) != USB_OTG_GRSTCTL_CSRSTDONE);

    USB_OTG_GLB->GRSTCTL &= ~(USB_OTG_GRSTCTL_CSRST);

    udelay(1000);

    return 0;
}

static inline int dwc2_core_init(void)
{
    int ret;
#if (CONFIG_USB_HS)
    USB_OTG_GLB->GCCFG &= ~(USB_OTG_GCCFG_PWRDWN);

    /* Init The ULPI Interface */
    USB_OTG_GLB->GUSBCFG &= ~(USB_OTG_GUSBCFG_TSDPS | USB_OTG_GUSBCFG_ULPIFSLS | USB_OTG_GUSBCFG_PHYSEL);

    /* Select vbus source */
    USB_OTG_GLB->GUSBCFG &= ~(USB_OTG_GUSBCFG_ULPIEVBUSD | USB_OTG_GUSBCFG_ULPIEVBUSI);

    /* Reset after a PHY select */
    ret = dwc2_reset();
#else
    /* Select FS Embedded PHY */
    USB_OTG_GLB->GUSBCFG |= USB_OTG_GUSBCFG_PHYSEL;

    /* Reset after a PHY select */
    ret = dwc2_reset();
    /* Activate the USB Transceiver */
    USB_OTG_GLB->GCCFG |= USB_OTG_GCCFG_PWRDWN;
#endif
    return ret;
}

static inline void dwc2_set_mode(uint8_t mode)
{
    USB_OTG_GLB->GUSBCFG &= ~(USB_OTG_GUSBCFG_FHMOD | USB_OTG_GUSBCFG_FDMOD);

    if (mode == USB_OTG_MODE_HOST) {
        USB_OTG_GLB->GUSBCFG |= USB_OTG_GUSBCFG_FHMOD;
    } else if (mode == USB_OTG_MODE_DEVICE) {
        USB_OTG_GLB->GUSBCFG |= USB_OTG_GUSBCFG_FDMOD;
    }
}

static inline int dwc2_flush_rxfifo(void)
{
    uint32_t count = 0;

    USB_OTG_GLB->GRSTCTL = USB_OTG_GRSTCTL_RXFFLSH;

    do {
        if (++count > 200000U) {
            return -1;
        }
    } while ((USB_OTG_GLB->GRSTCTL & USB_OTG_GRSTCTL_RXFFLSH) == USB_OTG_GRSTCTL_RXFFLSH);

    return 0;
}

static inline int dwc2_flush_txfifo(uint32_t num)
{
    uint32_t count = 0U;

    /* Databook / Linux dwc2_flush_tx_fifo(): only flush once the AHB master is
     * idle, otherwise a flush racing an in-flight DMA fetch can corrupt the
     * TxFIFO pointers. */
    while ((USB_OTG_GLB->GRSTCTL & USB_OTG_GRSTCTL_AHBIDL) == 0U) {
        if (++count > 200000U) {
            break;
        }
    }
    count = 0U;

    USB_OTG_GLB->GRSTCTL = (USB_OTG_GRSTCTL_TXFFLSH | (num << 6));

    do {
        if (++count > 200000U) {
            return -1;
        }
    } while ((USB_OTG_GLB->GRSTCTL & USB_OTG_GRSTCTL_TXFFLSH) == USB_OTG_GRSTCTL_TXFFLSH);

    return 0;
}

static void dwc2_set_turnaroundtime(uint32_t hclk, uint8_t speed)
{
    uint32_t UsbTrd;

    /* The USBTRD is configured according to the tables below, depending on AHB frequency
  used by application. In the low AHB frequency range it is used to stretch enough the USB response
  time to IN tokens, the USB turnaround time, so to compensate for the longer AHB read access
  latency to the Data FIFO */
    if (speed == USB_OTG_SPEED_FULL) {
        if ((hclk >= 14200000U) && (hclk < 15000000U)) {
            /* hclk Clock Range between 14.2-15 MHz */
            UsbTrd = 0xFU;
        } else if ((hclk >= 15000000U) && (hclk < 16000000U)) {
            /* hclk Clock Range between 15-16 MHz */
            UsbTrd = 0xEU;
        } else if ((hclk >= 16000000U) && (hclk < 17200000U)) {
            /* hclk Clock Range between 16-17.2 MHz */
            UsbTrd = 0xDU;
        } else if ((hclk >= 17200000U) && (hclk < 18500000U)) {
            /* hclk Clock Range between 17.2-18.5 MHz */
            UsbTrd = 0xCU;
        } else if ((hclk >= 18500000U) && (hclk < 20000000U)) {
            /* hclk Clock Range between 18.5-20 MHz */
            UsbTrd = 0xBU;
        } else if ((hclk >= 20000000U) && (hclk < 21800000U)) {
            /* hclk Clock Range between 20-21.8 MHz */
            UsbTrd = 0xAU;
        } else if ((hclk >= 21800000U) && (hclk < 24000000U)) {
            /* hclk Clock Range between 21.8-24 MHz */
            UsbTrd = 0x9U;
        } else if ((hclk >= 24000000U) && (hclk < 27700000U)) {
            /* hclk Clock Range between 24-27.7 MHz */
            UsbTrd = 0x8U;
        } else if ((hclk >= 27700000U) && (hclk < 32000000U)) {
            /* hclk Clock Range between 27.7-32 MHz */
            UsbTrd = 0x7U;
        } else /* if(hclk >= 32000000) */
        {
            /* hclk Clock Range between 32-200 MHz */
            UsbTrd = 0x6U;
        }
    } else if (speed == USB_OTG_SPEED_HIGH) {
    #if CONFIG_USB_BULK_UVC
        UsbTrd = 5;
    #else
        UsbTrd = USBD_HS_TRDT_VALUE;
    #endif
    } else {
    #if CONFIG_USB_BULK_UVC
        UsbTrd = 5;
    #else
        UsbTrd = USBD_DEFAULT_TRDT_VALUE;
    #endif
    }

    USB_OTG_GLB->GUSBCFG &= ~USB_OTG_GUSBCFG_TRDT;
    USB_OTG_GLB->GUSBCFG |= (uint32_t)((UsbTrd << 10) & USB_OTG_GUSBCFG_TRDT);
}

static void dwc2_set_txfifo(uint8_t fifo, uint16_t size)
{
    uint8_t i;
    uint32_t Tx_Offset;

    /*  TXn min size = 16 words. (n  : Transmit FIFO index)
      When a TxFIFO is not used, the Configuration should be as follows:
          case 1 :  n > m    and Txn is not used    (n,m  : Transmit FIFO indexes)
         --> Txm can use the space allocated for Txn.
         case2  :  n < m    and Txn is not used    (n,m  : Transmit FIFO indexes)
         --> Txn should be configured with the minimum space of 16 words
     The FIFO is used optimally when used TxFIFOs are allocated in the top
         of the FIFO.Ex: use EP1 and EP2 as IN instead of EP1 and EP3 as IN ones.
     When DMA is used 3n * FIFO locations should be reserved for internal DMA registers */

    Tx_Offset = USB_OTG_GLB->GRXFSIZ;

    if (fifo == 0U) {
        USB_OTG_GLB->DIEPTXF0_HNPTXFSIZ = ((uint32_t)size << 16) | Tx_Offset;
    } else {
        Tx_Offset += (USB_OTG_GLB->DIEPTXF0_HNPTXFSIZ) >> 16;
        for (i = 0U; i < (fifo - 1U); i++) {
            Tx_Offset += (USB_OTG_GLB->DIEPTXF[i] >> 16);
        }

        /* Multiply Tx_Size by 2 to get higher performance */
        USB_OTG_GLB->DIEPTXF[fifo - 1U] = ((uint32_t)size << 16) | Tx_Offset;
    }
}

static uint8_t dwc2_get_devspeed(void)
{
    uint8_t speed;
    uint32_t DevEnumSpeed = USB_OTG_DEV->DSTS & USB_OTG_DSTS_ENUMSPD;
    aos_debug_printf("DevEnumSpeed:%u\n", DevEnumSpeed);

    if (DevEnumSpeed == DSTS_ENUMSPD_HS_PHY_30MHZ_OR_60MHZ) {
        speed = USB_OTG_SPEED_HIGH;
    } else if ((DevEnumSpeed == DSTS_ENUMSPD_FS_PHY_30MHZ_OR_60MHZ) ||
               (DevEnumSpeed == DSTS_ENUMSPD_FS_PHY_48MHZ)) {
        speed = USB_OTG_SPEED_FULL;
    } else {
        speed = 0xFU;
    }

    return speed;
}

static void dwc2_ep0_start_read_setup(uint8_t *psetup)
{
    // if(USB_OTG_OUTEP(0U)->DOEPCTL & USB_OTG_DOEPCTL_EPENA){
    //     aos_debug_printf("EER:ep0 start read, 0x%08x\n", USB_OTG_OUTEP(0U)->DOEPCTL);
    // }

    USB_OTG_OUTEP(0U)->DOEPTSIZ = 0U;
    USB_OTG_OUTEP(0U)->DOEPTSIZ |= (USB_OTG_DOEPTSIZ_PKTCNT & (1U << 19));
    USB_OTG_OUTEP(0U)->DOEPTSIZ |= (3U * 8U);
    USB_OTG_OUTEP(0U)->DOEPTSIZ |= USB_OTG_DOEPTSIZ_STUPCNT;

#if CONFIG_USB_DWC2_DMA_ENABLE
    if(fifo_dma_mode == ON){
        USB_OTG_OUTEP(0U)->DOEPDMA = (intptr_t)psetup;
        /* EP enable */
        //USB_OTG_OUTEP(0U)->DOEPCTL |= USB_OTG_DOEPCTL_CNAK;
        USB_OTG_OUTEP(0U)->DOEPCTL |= USB_OTG_DOEPCTL_EPENA;
        USB_OTG_OUTEP(0U)->DOEPCTL |= USB_OTG_DOEPCTL_USBAEP;
    }else{
        USB_OTG_OUTEP(0U)->DOEPDMA = (intptr_t)0;
    }
#endif
    // aos_debug_printf("ep0 read setup, 0x%08x\n", USB_OTG_OUTEP(0U)->DOEPCTL);
}

void dwc2_ep_write(uint8_t ep_idx, uint8_t *src, uint16_t len)
{
    uint32_t *pSrc = (uint32_t *)src;
    uint32_t count32b, i;

    count32b = ((uint32_t)len + 3U) / 4U;
    for (i = 0U; i < count32b; i++) {
        USB_OTG_FIFO((uint32_t)ep_idx) = __UNALIGNED_UINT32_READ(pSrc);
        pSrc++;
    }
}

void dwc2_ep_read(uint8_t *dest, uint16_t len)
{
    uint32_t *pDest = (uint32_t *)dest;
    uint32_t i;
    uint32_t count32b = ((uint32_t)len + 3U) / 4U;

    for (i = 0U; i < count32b; i++) {
        __UNALIGNED_UINT32_WRITE(pDest, USB_OTG_FIFO(0U));
        pDest++;
    }
}

static void dwc2_tx_fifo_empty_procecss(uint8_t ep_idx)
{
    uint32_t len;
    uint32_t len32b;
    uint32_t fifoemptymsk;

    len = g_dwc2_udc.in_ep[ep_idx].xfer_len - g_dwc2_udc.in_ep[ep_idx].actual_xfer_len;
    if (len > g_dwc2_udc.in_ep[ep_idx].ep_mps) {
        len = g_dwc2_udc.in_ep[ep_idx].ep_mps;
    }

    len32b = (len + 3U) / 4U;

    while (((USB_OTG_INEP(ep_idx)->DTXFSTS & USB_OTG_DTXFSTS_INEPTFSAV) >= len32b) &&
           (g_dwc2_udc.in_ep[ep_idx].actual_xfer_len < g_dwc2_udc.in_ep[ep_idx].xfer_len) && (g_dwc2_udc.in_ep[ep_idx].xfer_len != 0U)) {
        /* Write the FIFO */
        len = g_dwc2_udc.in_ep[ep_idx].xfer_len - g_dwc2_udc.in_ep[ep_idx].actual_xfer_len;
        if (len > g_dwc2_udc.in_ep[ep_idx].ep_mps) {
            len = g_dwc2_udc.in_ep[ep_idx].ep_mps;
        }

        dwc2_ep_write(ep_idx, g_dwc2_udc.in_ep[ep_idx].xfer_buf, len);
        g_dwc2_udc.in_ep[ep_idx].xfer_buf += len;
        g_dwc2_udc.in_ep[ep_idx].actual_xfer_len += len;
    }

    if (g_dwc2_udc.in_ep[ep_idx].xfer_len <= g_dwc2_udc.in_ep[ep_idx].actual_xfer_len) {
        fifoemptymsk = (uint32_t)(0x1UL << (ep_idx & 0x0f));
        USB_OTG_DEV->DIEPEMPMSK &= ~fifoemptymsk;
    }
}

/**
  * @brief  dwc2_get_glb_intstatus: return the global USB interrupt status
  * @retval status
  */
static inline uint32_t dwc2_get_glb_intstatus(void)
{
    uint32_t tmpreg;

    tmpreg = USB_OTG_GLB->GINTSTS;
    tmpreg &= USB_OTG_GLB->GINTMSK;

    return tmpreg;
}

/**
  * @brief  dwc2_get_outeps_intstatus: return the USB device OUT endpoints interrupt status
  * @retval status
  */
static inline uint32_t dwc2_get_outeps_intstatus(void)
{
    uint32_t tmpreg;

    tmpreg = USB_OTG_DEV->DAINT;
    tmpreg &= USB_OTG_DEV->DAINTMSK;

    return ((tmpreg & 0xffff0000U) >> 16);
}

/**
  * @brief  dwc2_get_ineps_intstatus: return the USB device IN endpoints interrupt status
  * @retval status
  */
static inline uint32_t dwc2_get_ineps_intstatus(void)
{
    uint32_t tmpreg;

    tmpreg = USB_OTG_DEV->DAINT;
    tmpreg &= USB_OTG_DEV->DAINTMSK;

    return ((tmpreg & 0xFFFFU));
}

/**
  * @brief  Returns Device OUT EP Interrupt register
  * @param  epnum  endpoint number
  *          This parameter can be a value from 0 to 15
  * @retval Device OUT EP Interrupt register
  */
static inline uint32_t dwc2_get_outep_intstatus(uint8_t epnum)
{
    uint32_t tmpreg;

    tmpreg = USB_OTG_OUTEP((uint32_t)epnum)->DOEPINT;
    tmpreg &= USB_OTG_DEV->DOEPMSK | USB_OTG_DOEPINT_STPKTRX_Msk;

    return tmpreg;
}

/**
  * @brief  Returns Device IN EP Interrupt register
  * @param  epnum  endpoint number
  *          This parameter can be a value from 0 to 15
  * @retval Device IN EP Interrupt register
  */
static inline uint32_t dwc2_get_inep_intstatus(uint8_t epnum)
{
    uint32_t tmpreg, msk, emp;

    msk = USB_OTG_DEV->DIEPMSK;
    emp = USB_OTG_DEV->DIEPEMPMSK;
    msk |= ((emp >> (epnum & 0x07)) & 0x1U) << 7;
    tmpreg = USB_OTG_INEP((uint32_t)epnum)->DIEPINT & msk;

    return tmpreg;
}

__WEAK void usb_dc_low_level_init(void)
{
    request_irq(30, USBD_IRQHandler, 0, "usbd", NULL);
}

__WEAK void usb_dc_low_level_deinit(void)
{
}

#if(CONFIG_USB_HS_FS_ADAPT == 1)
void usb_dc_register_enum_cb(void (*cb)(void))
{
    usb_dc_enum_cb = cb;
}
#endif

int usb_dc_init(void)
{
    int ret;
    uint16_t addr;

    // dwc2_get_hwparams();

    memset(&g_dwc2_udc, 0, sizeof(struct dwc2_udc));

    usb_dc_low_level_init();

    USB_OTG_DEV->DCTL |= USB_OTG_DCTL_SDIS;

    USB_OTG_GLB->GAHBCFG &= ~USB_OTG_GAHBCFG_GINT;

    ret = dwc2_core_init();

    /* Force Device Mode*/
    dwc2_set_mode(USB_OTG_MODE_DEVICE);

    for (uint8_t i = 0U; i < 15U; i++) {
        USB_OTG_GLB->DIEPTXF[i] = 0U;
    }
    // volatile uint32_t *reg;
    // reg =  (volatile uint32_t *)(0x3006040); *reg |= 0x1F000000;
    // reg =  (volatile uint32_t *)(0x3006044); *reg |= 0x30;

#if defined(STM32F7) || defined(STM32H7)
#ifdef CONFIG_DWC2_VBUS_SENSING_ENABLE
    /* Enable HW VBUS sensing */
    USB_OTG_GLB->GCCFG |= USB_OTG_GCCFG_VBDEN;
#else
    /* Deactivate VBUS Sensing B */
    USB_OTG_GLB->GCCFG &= ~USB_OTG_GCCFG_VBDEN;

    /* B-peripheral session valid override enable */
    USB_OTG_GLB->GOTGCTL |= USB_OTG_GOTGCTL_BVALOEN;
    USB_OTG_GLB->GOTGCTL |= USB_OTG_GOTGCTL_BVALOVAL;
#endif
#else
#ifdef CONFIG_DWC2_VBUS_SENSING_ENABLE
    /* Enable HW VBUS sensing */
    USB_OTG_GLB->GCCFG &= ~USB_OTG_GCCFG_NOVBUSSENS;
    USB_OTG_GLB->GCCFG |= USB_OTG_GCCFG_VBUSBSEN;
#else
    /*
     * Disable HW VBUS sensing. VBUS is internally considered to be always
     * at VBUS-Valid level (5V).
     */
    USB_OTG_GLB->GCCFG |= USB_OTG_GCCFG_NOVBUSSENS;
    USB_OTG_GLB->GCCFG &= ~USB_OTG_GCCFG_VBUSBSEN;
    USB_OTG_GLB->GCCFG &= ~USB_OTG_GCCFG_VBUSASEN;
#endif
#endif
    /* Restart the Phy Clock */
    USB_OTG_PCGCCTL = 0U;

    /* Device mode configuration */
    USB_OTG_DEV->DCFG |= DCFG_FRAME_INTERVAL_80;

#if CONFIG_USB_DWC2_PORT == HS_PORT
#if (CONFIG_USB_HS)
    /* Set Core speed to High speed mode */
    USB_OTG_DEV->DCFG |= USB_OTG_SPEED_HIGH;
#else

    USB_OTG_DEV->DCFG |= USB_OTG_SPEED_HIGH_IN_FULL;
#endif
#else
    USB_OTG_DEV->DCFG |= USB_OTG_SPEED_FULL;
#endif

    ret = dwc2_flush_txfifo(0x10U);
    ret = dwc2_flush_rxfifo();

    /* Clear all pending Device Interrupts */
    USB_OTG_DEV->DIEPMSK = 0U;
    USB_OTG_DEV->DOEPMSK = 0U;
    USB_OTG_DEV->DAINTMSK = 0U;

    /* Disable all interrupts. */
    USB_OTG_GLB->GINTMSK = 0U;
    /* Clear any pending interrupts */
    USB_OTG_GLB->GINTSTS = 0xBFFFFFFFU;

    /* Enable interrupts matching to the Device mode ONLY */
    USB_OTG_GLB->GINTMSK = USB_OTG_GINTMSK_USBRST | USB_OTG_GINTMSK_ENUMDNEM |
                           USB_OTG_GINTMSK_OEPINT | USB_OTG_GINTMSK_IEPINT |
                           USB_OTG_GINTMSK_USBSUSPM | USB_OTG_GINTMSK_WUIM |
                        #if CONFIG_USB_BULK_UVC
                           USB_OTG_GINTMSK_FSUSPM |
                        #endif
                           USB_OTG_GINTMSK_IISOIXFRM | USB_OTG_GINTMSK_PXFRM_IISOOXFRM;
#if CONFIG_USB_DWC2_DMA_ENABLE
    if(fifo_dma_mode == ON){
        USB_OTG_GLB->GAHBCFG |= USB_OTG_GAHBCFG_HBSTLEN_2;
        USB_OTG_GLB->GAHBCFG |= USB_OTG_GAHBCFG_DMAEN;
    }else{
        USB_OTG_GLB->GINTMSK |= USB_OTG_GINTMSK_RXFLVLM;
    }
#else
    USB_OTG_GLB->GINTMSK |= USB_OTG_GINTMSK_RXFLVLM;
#endif
#if CONFIG_DWC2_VBUS_SENSING
    USB_OTG_GLB->GINTMSK |= (USB_OTG_GINTMSK_OTGINT | USB_OTG_GINTMSK_SRQIM);
#endif
#if 0
    USB_OTG_GLB->GINTMSK |= USB_OTG_GINTMSK_SOFM;
#endif

    USB_OTG_GLB->GRXFSIZ = (CONFIG_USB_DWC2_RX_FIFO_SIZE / 4);
    addr = CONFIG_USB_DWC2_RX_FIFO_SIZE / 4 + (USB_OTG_GLB->DIEPTXF0_HNPTXFSIZ >> 16);
    dwc2_set_txfifo(0, CONFIG_USB_DWC2_TX0_FIFO_SIZE / 4);
    addr += CONFIG_USB_DWC2_RX_FIFO_SIZE / 4;
    dwc2_set_txfifo(1, CONFIG_USB_DWC2_TX1_FIFO_SIZE / 4);
    addr += CONFIG_USB_DWC2_TX1_FIFO_SIZE / 4;
#if USB_NUM_BIDIR_ENDPOINTS > 2
    dwc2_set_txfifo(2, CONFIG_USB_DWC2_TX2_FIFO_SIZE / 4);
    addr += CONFIG_USB_DWC2_TX2_FIFO_SIZE / 4;
#endif
#if USB_NUM_BIDIR_ENDPOINTS > 3
    dwc2_set_txfifo(3, CONFIG_USB_DWC2_TX3_FIFO_SIZE / 4);
    addr += CONFIG_USB_DWC2_TX3_FIFO_SIZE / 4;
#endif
#if USB_NUM_BIDIR_ENDPOINTS > 4
    dwc2_set_txfifo(4, CONFIG_USB_DWC2_TX4_FIFO_SIZE / 4);
    addr += CONFIG_USB_DWC2_TX4_FIFO_SIZE / 4;
#endif
#if USB_NUM_BIDIR_ENDPOINTS > 5
    dwc2_set_txfifo(5, CONFIG_USB_DWC2_TX5_FIFO_SIZE / 4);
    addr += CONFIG_USB_DWC2_TX5_FIFO_SIZE / 4;
#endif
#if USB_NUM_BIDIR_ENDPOINTS > 6
    dwc2_set_txfifo(6, CONFIG_USB_DWC2_TX6_FIFO_SIZE / 4);
    addr += CONFIG_USB_DWC2_TX6_FIFO_SIZE / 4;
#endif
    USB_OTG_GLB->GDFIFOCFG = addr << 16 | 0xc00;

    USB_OTG_GLB->GAHBCFG |= USB_OTG_GAHBCFG_GINT;
    USB_OTG_DEV->DCTL &= ~USB_OTG_DCTL_SDIS;
    /* DCTL[15] IgnrFrmNum: an armed ISO IN packet goes out on the next IN token
     * regardless of even/odd frame, and an incomplete ISO IN only needs the
     * parity re-toggled (see IISOIXFR below).  Keep this vendor scheme: the
     * Linux-style alternative (clear this bit, EPDIS the ep from IISOIXFR and
     * re-arm on EPDISD) was tried on cv1900b and the ISR EPDIS intermittently
     * never completed (DIEPCTL=c0478400, EPENA/EPDIS stuck), killing the stream.
     * Note: with high-bandwidth ISO (DIEPTSIZ.MC>1) this mode froze the stream
     * (DIEPTSIZ=40100000: PKTCNT left, TxFIFO empty); keep UVC at one packet
     * per microframe (usbd_uvc.c uvc_get_trans_size). */
    USB_OTG_DEV->DCTL |= (0x1U << 15);

    return ret;
}

int usb_dc_deinit(void)
{
    usb_dc_low_level_deinit();
    /* Clear Pending interrupt */
    for (uint8_t i = 0U; i < 15U; i++) {
        USB_OTG_INEP(i)->DIEPINT = 0xFB7FU;
        USB_OTG_OUTEP(i)->DOEPINT = 0xFB7FU;
    }

    /* Clear interrupt masks */
    USB_OTG_DEV->DIEPMSK = 0U;
    USB_OTG_DEV->DOEPMSK = 0U;
    USB_OTG_DEV->DAINTMSK = 0U;

    /* Flush the FIFO */
    dwc2_flush_txfifo(0x10U);
    dwc2_flush_rxfifo();

    USB_OTG_DEV->DCTL |= USB_OTG_DCTL_SDIS;

    return 0;
}

int usbd_set_address(const uint8_t addr)
{
    USB_OTG_DEV->DCFG &= ~(USB_OTG_DCFG_DAD);
    USB_OTG_DEV->DCFG |= ((uint32_t)addr << 4) & USB_OTG_DCFG_DAD;
    //aos_debug_printf("after set address, DCFG:0x%08x\n", USB_OTG_DEV->DCFG);
    return 0;
}

uint8_t usbd_get_port_speed(const uint8_t port)
{
    uint8_t speed;
    uint32_t DevEnumSpeed = USB_OTG_DEV->DSTS & USB_OTG_DSTS_ENUMSPD;

    if (DevEnumSpeed == DSTS_ENUMSPD_HS_PHY_30MHZ_OR_60MHZ) {
        speed = USB_SPEED_HIGH;
    } else if ((DevEnumSpeed == DSTS_ENUMSPD_FS_PHY_30MHZ_OR_60MHZ) ||
               (DevEnumSpeed == DSTS_ENUMSPD_FS_PHY_48MHZ)) {
        speed = USB_SPEED_FULL;
    } else {
        speed = USB_SPEED_FULL;
    }

    return speed;
}

int usbd_ep_open(const struct usbd_endpoint_cfg *ep_cfg)
{
    uint8_t ep_idx = USB_EP_GET_IDX(ep_cfg->ep_addr);
#if CONFIG_USB_BULK_UVC
    uint8_t ep_next = (ep_idx + 1) % USB_NUM_BIDIR_ENDPOINTS;
#endif
    uint16_t ep_mps;

    if (ep_idx > (USB_NUM_BIDIR_ENDPOINTS - 1)) {
        USB_LOG_ERR("Ep addr %d overflow\r\n", ep_cfg->ep_addr);
        USB_LOG_ERR("ep_idx %d, USB_NUM_BIDIR_ENDPOINTS %d\r\n", ep_idx, USB_NUM_BIDIR_ENDPOINTS);
        return -1;
    }

#if CONFIG_USB_DWC2_DMA_ENABLE
    if(ep_idx > 0){
        fifo_dma_mode = ON;
        USB_OTG_GLB->GINTMSK &= ~USB_OTG_GINTMSK_RXFLVLM;
        USB_OTG_GLB->GAHBCFG |= USB_OTG_GAHBCFG_HBSTLEN_2;
        USB_OTG_GLB->GAHBCFG |= USB_OTG_GAHBCFG_DMAEN;
    }
#endif

    if (USB_EP_DIR_IS_OUT(ep_cfg->ep_addr)) {
        g_dwc2_udc.out_ep[ep_idx].ep_mps = ep_cfg->ep_mps;
        g_dwc2_udc.out_ep[ep_idx].ep_type = ep_cfg->ep_type;
        g_dwc2_udc.out_ep[ep_idx].ep_enable = true;
        g_dwc2_udc.out_ep[ep_idx].ep_interval = ep_cfg->ep_interval;

        USB_OTG_DEV->DAINTMSK |= USB_OTG_DAINTMSK_OEPM & (uint32_t)(1UL << (16 + ep_idx));

        ep_mps = ep_cfg->ep_mps;
        if (ep_idx == 0) {
            switch (ep_cfg->ep_mps) {
                case 8:
                    ep_mps = EP_MPS_8;
                    break;
                case 16:
                    ep_mps = EP_MPS_16;
                    break;
                case 32:
                    ep_mps = EP_MPS_32;
                    break;
                case 64:
                    ep_mps = EP_MPS_64;
                    break;
            }
        }

        USB_OTG_OUTEP(ep_idx)->DOEPCTL &= ~USB_OTG_DOEPCTL_EPDIS;
        if ((USB_OTG_OUTEP(ep_idx)->DOEPCTL & USB_OTG_DOEPCTL_USBAEP) == 0) {
            USB_OTG_OUTEP(ep_idx)->DOEPCTL |= (ep_mps & USB_OTG_DOEPCTL_MPSIZ) |
                                            ((uint32_t)ep_cfg->ep_type << USB_OTG_DIEPCTL_EPTYP_Pos) |
                                            USB_OTG_DIEPCTL_SD0PID_SEVNFRM |
                                            USB_OTG_DOEPCTL_USBAEP;
        }
    } else {
        g_dwc2_udc.in_ep[ep_idx].ep_mps = ep_cfg->ep_mps;
        g_dwc2_udc.in_ep[ep_idx].ep_type = ep_cfg->ep_type;
        g_dwc2_udc.in_ep[ep_idx].ep_enable = true;
        g_dwc2_udc.in_ep[ep_idx].ep_interval = ep_cfg->ep_interval;

        USB_OTG_DEV->DAINTMSK |= USB_OTG_DAINTMSK_IEPM & (uint32_t)(1UL << ep_idx);
    #if CONFIG_USB_BULK_UVC
        USB_OTG_INEP(ep_idx)->DIEPCTL |= (ep_cfg->ep_mps & USB_OTG_DIEPCTL_MPSIZ) |
                                         ((uint32_t)ep_cfg->ep_type << USB_OTG_DIEPCTL_EPTYP_Pos) |
                                         (ep_idx << USB_OTG_DIEPCTL_TXFNUM_Pos) |
                                         (ep_next << USB_OTG_DIEPCTL_NEXTEP_Pos) |
                                         USB_OTG_DIEPCTL_SD0PID_SEVNFRM |
                                         USB_OTG_DIEPCTL_USBAEP;
    #else
        USB_OTG_INEP(ep_idx)->DIEPCTL |= (ep_cfg->ep_mps & USB_OTG_DIEPCTL_MPSIZ) |
                                         ((uint32_t)ep_cfg->ep_type << 18) | (ep_idx << 22) |
                                         USB_OTG_DIEPCTL_SD0PID_SEVNFRM |
                                         USB_OTG_DIEPCTL_USBAEP;
    #endif
    }
    return 0;
}

/* Disable an IN endpoint from thread context following the databook:
 *   SNAK -> wait INEPNE -> EPDIS|SNAK -> wait EPDISD -> flush TxFIFO.
 * EPDISD may be consumed by the ISR (EPDM unmasked) -> also accept epdisd_seen.
 * Returns 0 on success, -1 if EPDISD never came (FIFO is flushed regardless). */
static int dwc2_in_ep_wait_epdisd(uint8_t ep_idx, uint32_t timeout_us)
{
    struct dwc2_ep_state *st = &g_dwc2_udc.in_ep[ep_idx];
    uint32_t count = 0;

    while (!(USB_OTG_INEP(ep_idx)->DIEPINT & USB_OTG_DIEPINT_EPDISD) && !st->epdisd_seen) {
        udelay(1);
        if (++count > timeout_us)
            return -1;
    }
    USB_OTG_INEP(ep_idx)->DIEPINT = USB_OTG_DIEPINT_EPDISD;
    st->epdisd_seen = 0;
    return 0;
}

static int dwc2_in_ep_disable_sync(uint8_t ep_idx, uint32_t timeout_us)
{
    struct dwc2_ep_state *st = &g_dwc2_udc.in_ep[ep_idx];
    uint32_t count;
    int ret = 0;

    /* From here on the ISR must neither complete nor re-arm this endpoint --
     * the thread owns it until we are done. */
    st->thread_disable = 1;

    if (USB_OTG_INEP(ep_idx)->DIEPCTL & USB_OTG_DIEPCTL_EPENA) {
        st->epdisd_seen = 0;
        USB_OTG_INEP(ep_idx)->DIEPINT = USB_OTG_DIEPINT_INEPNE | USB_OTG_DIEPINT_EPDISD;
        USB_OTG_INEP(ep_idx)->DIEPCTL |= USB_OTG_DIEPCTL_SNAK;
        count = 0;
        while (!(USB_OTG_INEP(ep_idx)->DIEPCTL & USB_OTG_DIEPCTL_NAKSTS) &&
               !(USB_OTG_INEP(ep_idx)->DIEPINT & USB_OTG_DIEPINT_INEPNE)) {
            udelay(1);
            if (++count > 1000U) {   /* 1ms; databook says this is quick */
                aos_debug_printf("IN ep(%02x) disable: NAK timeout DIEPCTL=%08x DIEPINT=%08x\n",
                                 ep_idx, USB_OTG_INEP(ep_idx)->DIEPCTL, USB_OTG_INEP(ep_idx)->DIEPINT);
                break;
            }
        }
        USB_OTG_INEP(ep_idx)->DIEPCTL |= USB_OTG_DIEPCTL_EPDIS | USB_OTG_DIEPCTL_SNAK;
        if (dwc2_in_ep_wait_epdisd(ep_idx, timeout_us) != 0) {
            /* Note: DCTL.SGINAK only covers NON-periodic IN endpoints, it is no
             * help for a wedged ISO endpoint, so there is no further fallback
             * short of a core soft reset. */
            aos_debug_printf("IN ep(%02x) disable: EPDISD timeout DIEPCTL=%08x DIEPTSIZ=%08x DIEPINT=%08x\n",
                             ep_idx, USB_OTG_INEP(ep_idx)->DIEPCTL, USB_OTG_INEP(ep_idx)->DIEPTSIZ,
                             USB_OTG_INEP(ep_idx)->DIEPINT);
            ret = -1;
        }
    }
    USB_OTG_INEP(ep_idx)->DIEPCTL &= ~(USB_OTG_DIEPCTL_EPDIS | USB_OTG_DIEPCTL_EPENA);
    dwc2_flush_txfifo(ep_idx);
    USB_OTG_INEP(ep_idx)->DIEPINT = USB_OTG_INEP(ep_idx)->DIEPINT;   /* clear stale status */
    st->xfer_len = 0;
    st->actual_xfer_len = 0;
    st->thread_disable = 0;
    return ret;
}

int usbd_ep_close(const uint8_t ep)
{
    uint32_t count = 0U;
    uint8_t ep_idx = USB_EP_GET_IDX(ep);

    if (USB_EP_DIR_IS_OUT(ep)) {

        if (USB_OTG_OUTEP(ep_idx)->DOEPCTL & USB_OTG_DOEPCTL_EPENA) {
           // aos_debug_printf("set global out nak\n");

            USB_OTG_GLB->GINTSTS |= USB_OTG_GINTSTS_BOUTNAKEFF;
            USB_OTG_DEV->DCTL |= USB_OTG_DCTL_SGONAK;
            USB_OTG_DEV->DCTL &= ~USB_OTG_DCTL_CGONAK;

            /* Wait for Global OUT NAK effective interrupt */
            do {
                udelay(10);
                if (++count > 1000) {
                    aos_debug_printf("failed goutnakeff\n");
                    break;
                }
            } while ((USB_OTG_GLB->GINTSTS & USB_OTG_GINTSTS_BOUTNAKEFF) == 0);

           // aos_debug_printf("goutnakeff success?\n");

            /* Clear Global OUT NAK effective interrupt */
            USB_OTG_GLB->GINTSTS |= USB_OTG_GINTSTS_BOUTNAKEFF;

            /* Disable endpoint */
            USB_OTG_OUTEP(ep_idx)->DOEPCTL |= USB_OTG_DOEPCTL_EPENA;
            USB_OTG_OUTEP(ep_idx)->DOEPCTL |= USB_OTG_DOEPCTL_SNAK;
            USB_OTG_OUTEP(ep_idx)->DOEPCTL |= USB_OTG_DOEPCTL_EPDIS;

            /* Wait for endpoint disabled interrupt */
            count = 0;
            do {
                udelay(10);
                if (++count > 50000) {
                    aos_debug_printf("OUT ep disabled failed\n");
                    break;
                }
            } while ((USB_OTG_OUTEP(ep_idx)->DOEPINT & USB_OTG_DOEPINT_EPDISD) == 0);
          //  aos_debug_printf("OUT EP disabled success?\n");


            /* Clear and unmask endpoint disabled interrupt */
            USB_OTG_OUTEP(ep_idx)->DOEPINT |= USB_OTG_DOEPINT_EPDISD;

            /* Clear Global OUT NAK */
            USB_OTG_DEV->DCTL &= ~USB_OTG_DCTL_SGONAK;
            USB_OTG_DEV->DCTL |= USB_OTG_DCTL_CGONAK;

            USB_OTG_OUTEP(ep_idx)->DOEPCTL &= ~(USB_OTG_DOEPCTL_EPDIS | USB_OTG_DOEPCTL_EPENA);
        }

        USB_OTG_INEP(ep_idx)->DIEPCTL &= ~(USB_OTG_DIEPCTL_USBAEP);

        USB_OTG_DEV->DAINTMSK &= ~(USB_OTG_DAINTMSK_OEPM & ((uint32_t)(1UL << (ep_idx & 0x07)) << 16));
        /* Disable endpoint interrupts */
        USB_OTG_DEV->DAINTMSK &= ~(USB_OTG_DAINTMSK_OEPM & ((uint32_t)(1UL << ((ep_idx & 0x07) + 16))));

        USB_OTG_OUTEP(ep_idx)->DOEPCTL &= ~USB_OTG_DOEPCTL_USBAEP;
    } else {

        if (dwc2_in_ep_disable_sync(ep_idx, 20000U) != 0) {
            aos_debug_printf("IN ep(%02x) close timeout\n", ep_idx);
        }

        /* Disable endpoint interrupts */
        // USB_OTG_DEV->DEACHMSK &= ~(USB_OTG_DAINTMSK_IEPM & (uint32_t)(1UL << (ep_idx & 0x07)));
        USB_OTG_DEV->DAINTMSK &= ~(USB_OTG_DAINTMSK_IEPM & (uint32_t)(1UL << (ep_idx & 0x07)));

        USB_OTG_INEP(ep_idx)->DIEPCTL &= ~(USB_OTG_DIEPCTL_USBAEP |
                                           USB_OTG_DIEPCTL_MPSIZ |
                                           USB_OTG_DIEPCTL_TXFNUM |
                                           USB_OTG_DIEPCTL_SD0PID_SEVNFRM |
                                           USB_OTG_DIEPCTL_EPTYP);
    }
    return 0;
}


/* Dump the IN endpoint + core state (thread context only).
 * DSTS is sampled twice 2ms apart: if the SOF frame number (bits 21:8) does not
 * advance the host has stopped sending SOFs (bus suspended / port dead); if
 * SUSPSTS (bit0) is set the core is in suspend and EP disable can never finish. */
void usbd_ep_dump_in(const uint8_t ep)
{
    uint8_t ep_idx = USB_EP_GET_IDX(ep);
    uint32_t dsts0 = USB_OTG_DEV->DSTS;
    uint32_t dsts1;

    aos_msleep(2);
    dsts1 = USB_OTG_DEV->DSTS;

    aos_debug_printf("[DWC2 IN%u] DIEPCTL=%08x DIEPTSIZ=%08x DIEPINT=%08x DIEPDMA=%08x DAINTMSK=%08x "
                     "GINTSTS=%08x DCTL=%08x PCGCCTL=%08x\n",
                     ep_idx, USB_OTG_INEP(ep_idx)->DIEPCTL, USB_OTG_INEP(ep_idx)->DIEPTSIZ,
                     USB_OTG_INEP(ep_idx)->DIEPINT, USB_OTG_INEP(ep_idx)->DIEPDMA,
                     USB_OTG_DEV->DAINTMSK, USB_OTG_GLB->GINTSTS, USB_OTG_DEV->DCTL,
                     (uint32_t)USB_OTG_PCGCCTL);
    aos_debug_printf("[DWC2 IN%u] DTXFSTS=%u words free, DIEPTXF=%08x GAHBCFG=%08x GDFIFOCFG=%08x GHWCFG3=%08x\n",
                     ep_idx, USB_OTG_INEP(ep_idx)->DTXFSTS & 0xFFFF,
                     ep_idx ? USB_OTG_GLB->DIEPTXF[ep_idx - 1] : USB_OTG_GLB->DIEPTXF0_HNPTXFSIZ,
                     USB_OTG_GLB->GAHBCFG, USB_OTG_GLB->GDFIFOCFG, USB_OTG_GLB->GHWCFG3);
    aos_debug_printf("[DWC2 IN%u] DSTS=%08x->%08x sof=%u->%u(2ms) susp=%u | cnt: rst=%u susp=%u wkup=%u iso_incomp=%u | "
                     "drv xfer_len=%u actual=%u ep_enable=%u\n",
                     ep_idx, dsts0, dsts1, (dsts0 >> 8) & 0x3fff, (dsts1 >> 8) & 0x3fff, dsts1 & 1,
                     g_dwc2_usbrst_cnt, g_dwc2_usbsusp_cnt, g_dwc2_wkup_cnt, g_dwc2_iso_in_incomp_cnt,
                     g_dwc2_udc.in_ep[ep_idx].xfer_len, g_dwc2_udc.in_ep[ep_idx].actual_xfer_len,
                     g_dwc2_udc.in_ep[ep_idx].ep_enable);
    /* Short line (the console truncates the long ones above): DCTL[15] =
     * IgnrFrmNum, GRSTCTL[31] = AHB master idle, [30] = DMA request pending. */
    aos_debug_printf("[DWC2 IN%u] DCTL=%08x GRSTCTL=%08x ahbidl=%u dmareq=%u stale_flush=%u\n",
                     ep_idx, USB_OTG_DEV->DCTL, USB_OTG_GLB->GRSTCTL,
                     (USB_OTG_GLB->GRSTCTL >> 31) & 1, (USB_OTG_GLB->GRSTCTL >> 30) & 1,
                     g_dwc2_iso_in_stale_flush_cnt);
}

/* Recover a wedged IN endpoint: disable + flush the TxFIFO, then re-program
 * DIEPCTL from the saved ep state (mps/type/interval) so the next
 * usbd_ep_start_write starts from a clean hardware state.  Used by the UVC
 * class when an isochronous IN transfer never completes. Thread context only. */
int usbd_ep_reset(const uint8_t ep)
{
    uint8_t ep_idx = USB_EP_GET_IDX(ep);
#if CONFIG_USB_BULK_UVC
    uint8_t ep_next = (ep_idx + 1) % USB_NUM_BIDIR_ENDPOINTS;
#endif
    int ret = 0;

    if (ep_idx == 0 || ep_idx > (USB_NUM_BIDIR_ENDPOINTS - 1) || USB_EP_DIR_IS_OUT(ep)) {
        return -1;
    }
    if (!g_dwc2_udc.in_ep[ep_idx].ep_enable) {
        return -2;
    }

    if (dwc2_in_ep_disable_sync(ep_idx, 5000U) != 0) {
        /* EPDIS never completed: the periodic scheduler still owns the ep.
         * Last resort short of a core reset: deactivate the endpoint
         * (USBAEP=0, like usbd_ep_close) so the scheduler drops it, give the
         * core a couple of microframes, then re-program it from scratch. */
        USB_OTG_DEV->DAINTMSK &= ~(USB_OTG_DAINTMSK_IEPM & (uint32_t)(1UL << ep_idx));
        USB_OTG_INEP(ep_idx)->DIEPCTL &= ~(USB_OTG_DIEPCTL_USBAEP | USB_OTG_DIEPCTL_MPSIZ |
                                           USB_OTG_DIEPCTL_TXFNUM | USB_OTG_DIEPCTL_EPTYP);
        udelay(500);
        dwc2_flush_txfifo(ep_idx);
        USB_OTG_INEP(ep_idx)->DIEPINT = USB_OTG_INEP(ep_idx)->DIEPINT;
        aos_debug_printf("IN ep(%02x) reset: deactivated, DIEPCTL=%08x DIEPTSIZ=%08x\n",
                         ep_idx, USB_OTG_INEP(ep_idx)->DIEPCTL, USB_OTG_INEP(ep_idx)->DIEPTSIZ);
        ret = -3;
    }

    /* Clear any stale per-endpoint interrupt status and driver xfer state. */
    USB_OTG_INEP(ep_idx)->DIEPINT = USB_OTG_INEP(ep_idx)->DIEPINT;
    g_dwc2_udc.in_ep[ep_idx].xfer_buf = NULL;
    g_dwc2_udc.in_ep[ep_idx].xfer_len = 0;
    g_dwc2_udc.in_ep[ep_idx].actual_xfer_len = 0;

    /* Re-program DIEPCTL exactly like usbd_ep_open() does for an IN ep. */
    USB_OTG_INEP(ep_idx)->DIEPCTL &= ~(USB_OTG_DIEPCTL_MPSIZ | USB_OTG_DIEPCTL_TXFNUM |
                                       USB_OTG_DIEPCTL_EPTYP);
#if CONFIG_USB_BULK_UVC
    USB_OTG_INEP(ep_idx)->DIEPCTL |= (g_dwc2_udc.in_ep[ep_idx].ep_mps & USB_OTG_DIEPCTL_MPSIZ) |
                                     ((uint32_t)g_dwc2_udc.in_ep[ep_idx].ep_type << USB_OTG_DIEPCTL_EPTYP_Pos) |
                                     (ep_idx << USB_OTG_DIEPCTL_TXFNUM_Pos) |
                                     (ep_next << USB_OTG_DIEPCTL_NEXTEP_Pos) |
                                     USB_OTG_DIEPCTL_SD0PID_SEVNFRM |
                                     USB_OTG_DIEPCTL_USBAEP;
#else
    USB_OTG_INEP(ep_idx)->DIEPCTL |= (g_dwc2_udc.in_ep[ep_idx].ep_mps & USB_OTG_DIEPCTL_MPSIZ) |
                                     ((uint32_t)g_dwc2_udc.in_ep[ep_idx].ep_type << 18) | (ep_idx << 22) |
                                     USB_OTG_DIEPCTL_SD0PID_SEVNFRM |
                                     USB_OTG_DIEPCTL_USBAEP;
#endif
    USB_OTG_DEV->DAINTMSK |= USB_OTG_DAINTMSK_IEPM & (uint32_t)(1UL << ep_idx);

    return ret;
}

int usbd_ep_set_stall(const uint8_t ep)
{
    uint8_t ep_idx = USB_EP_GET_IDX(ep);

    if (USB_EP_DIR_IS_OUT(ep)) {
        if (((USB_OTG_OUTEP(ep_idx)->DOEPCTL & USB_OTG_DOEPCTL_EPENA) == 0U) && (ep_idx != 0U)) {
            USB_OTG_OUTEP(ep_idx)->DOEPCTL &= ~(USB_OTG_DOEPCTL_EPDIS);
        }
        USB_OTG_OUTEP(ep_idx)->DOEPCTL |= USB_OTG_DOEPCTL_STALL;
    } else {
        if (((USB_OTG_INEP(ep_idx)->DIEPCTL & USB_OTG_DIEPCTL_EPENA) == 0U) && (ep_idx != 0U)) {
            USB_OTG_INEP(ep_idx)->DIEPCTL &= ~(USB_OTG_DIEPCTL_EPDIS);
        }
        USB_OTG_INEP(ep_idx)->DIEPCTL |= USB_OTG_DIEPCTL_STALL;
    }
#if CONFIG_USB_DWC2_DMA_ENABLE
    if (fifo_dma_mode == ON){
        if (ep_idx == 0) {
            dwc2_ep0_start_read_setup((uint8_t *)&g_dwc2_udc.setup);
        }
    }
#endif
    return 0;
}

int usbd_ep_clear_stall(const uint8_t ep)
{
    uint8_t ep_idx = USB_EP_GET_IDX(ep);

    if (USB_EP_DIR_IS_OUT(ep)) {
        USB_OTG_OUTEP(ep_idx)->DOEPCTL &= ~USB_OTG_DOEPCTL_STALL;
        if ((g_dwc2_udc.out_ep[ep_idx].ep_type == USB_ENDPOINT_TYPE_INTERRUPT) ||
            (g_dwc2_udc.out_ep[ep_idx].ep_type == USB_ENDPOINT_TYPE_BULK)) {
            USB_OTG_OUTEP(ep_idx)->DOEPCTL |= USB_OTG_DOEPCTL_SD0PID_SEVNFRM; /* DATA0 */
        }
    } else {
        USB_OTG_INEP(ep_idx)->DIEPCTL &= ~USB_OTG_DIEPCTL_STALL;
        if ((g_dwc2_udc.in_ep[ep_idx].ep_type == USB_ENDPOINT_TYPE_INTERRUPT) ||
            (g_dwc2_udc.in_ep[ep_idx].ep_type == USB_ENDPOINT_TYPE_BULK)) {
            USB_OTG_INEP(ep_idx)->DIEPCTL |= USB_OTG_DIEPCTL_SD0PID_SEVNFRM; /* DATA0 */
        }
    }
    return 0;
}

int usbd_ep_is_stalled(const uint8_t ep, uint8_t *stalled)
{
    if (USB_EP_DIR_IS_OUT(ep)) {
    } else {
    }
    return 0;
}

int usbd_ep_start_write(const uint8_t ep, const uint8_t *data, uint32_t data_len)
{
    uint8_t ep_idx = USB_EP_GET_IDX(ep);
    uint32_t pktcnt = 0;
    const uint8_t *write_data = data;

    if (!write_data && data_len) {
        return -1;
    }
    if (!g_dwc2_udc.in_ep[ep_idx].ep_enable) {
        return -2;
    }

#if CONFIG_USB_DWC2_DMA_ENABLE
    if(fifo_dma_mode == ON){
        if ((intptr_t)write_data & (CONFIG_USB_ALIGN_SIZE - 1)) {
            if (data_len > EP_WRITE_BUFFER_SIZE) {
                USB_LOG_ERR("ep write data_len too large (%d > %d)\n", EP_WRITE_BUFFER_SIZE, data_len);
                return -3;
            }
            USB_LOG_INFO("DWC2 DMA write address NOT aligned, original address:%p, use tmp buffer:%p\n", write_data, ep_write_buffer);
            memcpy(ep_write_buffer, write_data, data_len);
            write_data = ep_write_buffer;
        }
    }
#endif

    g_dwc2_udc.in_ep[ep_idx].xfer_buf = (uint8_t *)write_data;
    g_dwc2_udc.in_ep[ep_idx].xfer_len = data_len;
    g_dwc2_udc.in_ep[ep_idx].actual_xfer_len = 0;

    /* ISO IN carries exactly one transfer at a time, so its TxFIFO must be empty
     * when the next one is armed.  On cv1900b it is not always: when an IN token
     * beats the DMA fetch the core answers with a ZLP (DIEPINT NAK + ITTXFE),
     * retires the packet, and the late-fetched 1024 bytes stay in the FIFO with no
     * packet accounting.  Three of those fill the 3072-byte FIFO (UVC STALL #1:
     * DTXFSTS=0, DIEPDMA==chunk start, XFRSIZ untouched) and the DMA can never
     * fetch again -> stream dead.  Drop the orphaned data before re-arming. */
    if (ep_idx != 0 && g_dwc2_udc.in_ep[ep_idx].ep_type == USB_ENDPOINT_TYPE_ISOCHRONOUS &&
        !(USB_OTG_INEP(ep_idx)->DIEPCTL & USB_OTG_DIEPCTL_EPENA)) {
        uint32_t depth = USB_OTG_GLB->DIEPTXF[ep_idx - 1] >> 16;

        if ((USB_OTG_INEP(ep_idx)->DTXFSTS & USB_OTG_DTXFSTS_INEPTFSAV) < depth) {
            dwc2_flush_txfifo(ep_idx);
            g_dwc2_iso_in_stale_flush_cnt++;
        }
    }

    USB_OTG_INEP(ep_idx)->DIEPTSIZ &= ~(USB_OTG_DIEPTSIZ_PKTCNT);
    USB_OTG_INEP(ep_idx)->DIEPTSIZ &= ~(USB_OTG_DIEPTSIZ_XFRSIZ);

    if (data_len == 0) {
        USB_OTG_INEP(ep_idx)->DIEPTSIZ |= (USB_OTG_DIEPTSIZ_PKTCNT & (1U << 19));
        USB_OTG_INEP(ep_idx)->DIEPCTL |= (USB_OTG_DIEPCTL_CNAK | USB_OTG_DIEPCTL_EPENA);
        return 0;
    }

    USB_OTG_INEP(ep_idx)->DIEPTSIZ &= ~(USB_OTG_DIEPTSIZ_MULCNT);
    if (ep_idx == 0) {
        if (data_len > g_dwc2_udc.in_ep[ep_idx].ep_mps) {
            data_len = g_dwc2_udc.in_ep[ep_idx].ep_mps;
        }
        g_dwc2_udc.in_ep[ep_idx].xfer_len = data_len;
        USB_OTG_INEP(ep_idx)->DIEPTSIZ |= (USB_OTG_DIEPTSIZ_PKTCNT & (1U << 19));
        USB_OTG_INEP(ep_idx)->DIEPTSIZ |= (USB_OTG_DIEPTSIZ_XFRSIZ & data_len);
        USB_OTG_INEP(ep_idx)->DIEPTSIZ |= (1 << USB_OTG_DIEPTSIZ_MULCNT_Pos);
    } else {
        pktcnt = (uint16_t)((data_len + g_dwc2_udc.in_ep[ep_idx].ep_mps - 1U) / g_dwc2_udc.in_ep[ep_idx].ep_mps);

        USB_OTG_INEP(ep_idx)->DIEPTSIZ |= (USB_OTG_DIEPTSIZ_PKTCNT & (pktcnt << 19));
        USB_OTG_INEP(ep_idx)->DIEPTSIZ |= (USB_OTG_DIEPTSIZ_XFRSIZ & data_len);
        if (pktcnt >= 1 && pktcnt <= 3) {
            USB_OTG_INEP(ep_idx)->DIEPTSIZ |= (pktcnt << USB_OTG_DIEPTSIZ_MULCNT_Pos);
        }
    }

    if (g_dwc2_udc.in_ep[ep_idx].ep_type == USB_ENDPOINT_TYPE_ISOCHRONOUS
        && g_dwc2_udc.in_ep[ep_idx].ep_interval == 1) {
        uint32_t dsts = USB_OTG_DEV->DSTS;
        /* Transmit in the NEXT microframe: program the parity opposite to the
         * current SOFFN. */
        if ((dsts & (1U << 8)) != 0U) {
            USB_OTG_INEP(ep_idx)->DIEPCTL |= USB_OTG_DIEPCTL_SD0PID_SEVNFRM;
            USB_OTG_INEP(ep_idx)->DIEPCTL &= ~USB_OTG_DIEPCTL_SODDFRM;
        } else {
            USB_OTG_INEP(ep_idx)->DIEPCTL &= ~USB_OTG_DIEPCTL_SD0PID_SEVNFRM;
            USB_OTG_INEP(ep_idx)->DIEPCTL |= USB_OTG_DIEPCTL_SODDFRM;
        }
    }

#if CONFIG_USB_DWC2_DMA_ENABLE
    if(fifo_dma_mode == ON){
        USB_OTG_INEP(ep_idx)->DIEPDMA = (intptr_t)write_data;
        csi_dcache_clean_range( (uint64_t *)write_data,
                            roundup(data_len, 64 /* ARCH_DMA_MINALIGN */));
    }
#endif

    USB_OTG_INEP(ep_idx)->DIEPCTL &= ~(USB_OTG_DIEPCTL_EPDIS | USB_OTG_DIEPCTL_SNAK);
    USB_OTG_INEP(ep_idx)->DIEPCTL |= (USB_OTG_DIEPCTL_CNAK | USB_OTG_DIEPCTL_EPENA);

#if (!CONFIG_USB_DWC2_DMA_ENABLE)
    /* Enable the Tx FIFO Empty Interrupt for this EP */
    if (data_len > 0U) {
        USB_OTG_DEV->DIEPEMPMSK |= 1UL << (ep_idx & 0x0f);
    }
#else
    if(fifo_dma_mode == OFF){
        if (data_len > 0U) {
            USB_OTG_DEV->DIEPEMPMSK |= 1UL << (ep_idx & 0x0f);
        }
    }
#endif

    return 0;
}


int usbd_ep_start_read(const uint8_t ep, uint8_t *data, uint32_t data_len)
{
    uint8_t ep_idx = USB_EP_GET_IDX(ep);
    uint32_t pktcnt = 0;

    if (!data && data_len) {
        return -1;
    }
    if (!g_dwc2_udc.out_ep[ep_idx].ep_enable) {
        return -2;
    }

    g_dwc2_udc.out_ep[ep_idx].xfer_buf = (uint8_t *)data;
    g_dwc2_udc.out_ep[ep_idx].xfer_len = data_len;
    g_dwc2_udc.out_ep[ep_idx].actual_xfer_len = 0;

    USB_OTG_OUTEP(ep_idx)->DOEPTSIZ &= ~(USB_OTG_DOEPTSIZ_PKTCNT);
    USB_OTG_OUTEP(ep_idx)->DOEPTSIZ &= ~(USB_OTG_DOEPTSIZ_XFRSIZ);
    if (data_len == 0) {
        USB_OTG_OUTEP(ep_idx)->DOEPTSIZ |= (USB_OTG_DOEPTSIZ_PKTCNT & (1 << 19));
        USB_OTG_OUTEP(ep_idx)->DOEPTSIZ |= (USB_OTG_DOEPTSIZ_XFRSIZ & g_dwc2_udc.out_ep[ep_idx].ep_mps);
        USB_OTG_OUTEP(ep_idx)->DOEPCTL |= (USB_OTG_DOEPCTL_CNAK | USB_OTG_DOEPCTL_EPENA);
        return 0;
    }

    if (ep_idx == 0) {
        if (data_len > g_dwc2_udc.out_ep[ep_idx].ep_mps) {
            data_len = g_dwc2_udc.out_ep[ep_idx].ep_mps;
        }
        g_dwc2_udc.out_ep[ep_idx].xfer_len = data_len;
        USB_OTG_OUTEP(ep_idx)->DOEPTSIZ |= (USB_OTG_DOEPTSIZ_PKTCNT & (1U << 19));
        USB_OTG_OUTEP(ep_idx)->DOEPTSIZ |= (USB_OTG_DOEPTSIZ_XFRSIZ & data_len);
    } else {
        pktcnt = (uint16_t)((data_len + g_dwc2_udc.out_ep[ep_idx].ep_mps - 1U) / g_dwc2_udc.out_ep[ep_idx].ep_mps);

        USB_OTG_OUTEP(ep_idx)->DOEPTSIZ |= (USB_OTG_DOEPTSIZ_PKTCNT & (pktcnt << 19));
        USB_OTG_OUTEP(ep_idx)->DOEPTSIZ |= (USB_OTG_DOEPTSIZ_XFRSIZ & data_len);
    }

#if CONFIG_USB_DWC2_DMA_ENABLE
     if(fifo_dma_mode == ON){
        if (((intptr_t)data) & (CONFIG_USB_ALIGN_SIZE - 1)) {
            USB_LOG_ERR("DWC2 DMA read address NOT aligned, original address:%p, temp buffer:%p\n", data, read_buffer);
            data = read_buffer;
        }
        USB_OTG_OUTEP(ep_idx)->DOEPDMA = (intptr_t)data;
        csi_dcache_invalid_range( (uint64_t *)data,
                    roundup(data_len, 64 /* ARCH_DMA_MINALIGN */));
    }
#endif

    if (g_dwc2_udc.out_ep[ep_idx].ep_type == USB_ENDPOINT_TYPE_ISOCHRONOUS
        && g_dwc2_udc.out_ep[ep_idx].ep_interval == 1) {
        if ((USB_OTG_DEV->DSTS & (1U << 8)) != 0U) {
            USB_OTG_OUTEP(ep_idx)->DOEPCTL |= USB_OTG_DOEPCTL_SD0PID_SEVNFRM;
            USB_OTG_OUTEP(ep_idx)->DOEPCTL &= ~USB_OTG_DOEPCTL_SODDFRM;
        } else {
            USB_OTG_OUTEP(ep_idx)->DOEPCTL &= ~USB_OTG_DOEPCTL_SD0PID_SEVNFRM;
            USB_OTG_OUTEP(ep_idx)->DOEPCTL |= USB_OTG_DOEPCTL_SODDFRM;
        }
    }

    USB_OTG_OUTEP(ep_idx)->DOEPCTL &= ~(USB_OTG_DOEPCTL_EPDIS | USB_OTG_DOEPCTL_SNAK);
    USB_OTG_OUTEP(ep_idx)->DOEPCTL |= (USB_OTG_DOEPCTL_CNAK | USB_OTG_DOEPCTL_EPENA);

    return 0;
}
void USBD_IRQHandler(void)
{
    uint32_t gint_status, temp, ep_idx, ep_intr, epint,daintmask;

    gint_status = dwc2_get_glb_intstatus();
    // printf("GINTSTS 0x%08x\n", gint_status);
    if ((USB_OTG_GLB->GINTSTS & 0x1U) == USB_OTG_MODE_DEVICE) {
        /* Avoid spurious interrupt */
        if (gint_status == 0) {
            return;
        }

//#if (!CONFIG_USB_DWC2_DMA_ENABLE || fifo_dma_mode != ON)
#if CONFIG_USB_DWC2_DMA_ENABLE
    if (fifo_dma_mode != ON)
#endif
    {
        /* Handle RxQLevel Interrupt */
        uint32_t read_count;
        if (gint_status & USB_OTG_GINTSTS_RXFLVL) {
            USB_MASK_INTERRUPT(USB_OTG_GLB, USB_OTG_GINTSTS_RXFLVL);

            temp = USB_OTG_GLB->GRXSTSP;
            ep_idx = temp & USB_OTG_GRXSTSP_EPNUM;

            if (((temp & USB_OTG_GRXSTSP_PKTSTS) >> USB_OTG_GRXSTSP_PKTSTS_Pos) == STS_DATA_UPDT) {
                read_count = (temp & USB_OTG_GRXSTSP_BCNT) >> 4;
                if (read_count != 0) {
                    dwc2_ep_read(g_dwc2_udc.out_ep[ep_idx].xfer_buf, read_count);
                    g_dwc2_udc.out_ep[ep_idx].xfer_buf += read_count;
                }
            } else if (((temp & USB_OTG_GRXSTSP_PKTSTS) >> USB_OTG_GRXSTSP_PKTSTS_Pos) == STS_SETUP_UPDT) {
                read_count = (temp & USB_OTG_GRXSTSP_BCNT) >> 4;
                dwc2_ep_read((uint8_t *)&g_dwc2_udc.setup, read_count);
            } else {
                /* ... */
            }
            USB_UNMASK_INTERRUPT(USB_OTG_GLB, USB_OTG_GINTSTS_RXFLVL);
        }
    }
        if (gint_status & USB_OTG_GINTSTS_OEPINT) {
            ep_idx = 0;
            ep_intr = dwc2_get_outeps_intstatus();
            while (ep_intr != 0U) {
                if ((ep_intr & 0x1U) != 0U) {
                    uint32_t DoepintReg = USB_OTG_OUTEP(ep_idx)->DOEPINT;
                    epint = dwc2_get_outep_intstatus(ep_idx);
                    USB_OTG_OUTEP(ep_idx)->DOEPINT = DoepintReg | epint;
                    if ((epint & USB_OTG_DOEPINT_XFRC) == USB_OTG_DOEPINT_XFRC) {
                        if (ep_idx == 0) {
                            if (g_dwc2_udc.out_ep[ep_idx].xfer_len == 0) {
                                /* Out status, start reading setup */
                                //udelay(3 * 1000);
                                // aos_debug_printf("A\n");
                                if (!(epint & USB_OTG_DOEPINT_STUP))
                                    dwc2_ep0_start_read_setup((uint8_t *)&g_dwc2_udc.setup);
                                // aos_debug_printf("B\n");
                            } else {
                                g_dwc2_udc.out_ep[ep_idx].actual_xfer_len = g_dwc2_udc.out_ep[ep_idx].xfer_len - ((USB_OTG_OUTEP(ep_idx)->DOEPTSIZ) & USB_OTG_DOEPTSIZ_XFRSIZ);
                                g_dwc2_udc.out_ep[ep_idx].xfer_len = 0;
                                #if CONFIG_USB_DWC2_DMA_ENABLE

                               if(fifo_dma_mode == ON){
                                    if (USB_OTG_OUTEP(ep_idx)->DOEPDMA !=
                                        roundup((intptr_t)g_dwc2_udc.out_ep[ep_idx].xfer_buf + g_dwc2_udc.out_ep[ep_idx].actual_xfer_len, 4)) {
                                        csi_dcache_invalid_range((void *)(uint64_t)USB_OTG_OUTEP(ep_idx)->DOEPDMA,roundup(g_dwc2_udc.out_ep[ep_idx].actual_xfer_len, 64 /* ARCH_DMA_MINALIGN */));
                                        memcpy(g_dwc2_udc.out_ep[ep_idx].xfer_buf, (void *)(uint64_t)USB_OTG_OUTEP(ep_idx)->DOEPDMA,
                                            g_dwc2_udc.out_ep[ep_idx].actual_xfer_len);

                                        USB_LOG_INFO("[%s:%d] %p, %08x, %u\n", __FUNCTION__, __LINE__,
                                            g_dwc2_udc.out_ep[ep_idx].xfer_buf, USB_OTG_OUTEP(ep_idx)->DOEPDMA,
                                            g_dwc2_udc.out_ep[ep_idx].actual_xfer_len);
                                    } else {
                                        csi_dcache_invalid_range( (uint64_t *)g_dwc2_udc.out_ep[ep_idx].xfer_buf,
                                                        roundup(g_dwc2_udc.out_ep[ep_idx].actual_xfer_len, 64 /* ARCH_DMA_MINALIGN */));
                                    }
                                }
                                #endif
                                usbd_event_ep_out_complete_handler(0x00, g_dwc2_udc.out_ep[ep_idx].actual_xfer_len);
                            }
                        } else {
                            g_dwc2_udc.out_ep[ep_idx].actual_xfer_len = g_dwc2_udc.out_ep[ep_idx].xfer_len - ((USB_OTG_OUTEP(ep_idx)->DOEPTSIZ) & USB_OTG_DOEPTSIZ_XFRSIZ);
                            g_dwc2_udc.out_ep[ep_idx].xfer_len = 0;

                            #if CONFIG_USB_DWC2_DMA_ENABLE
                            if(fifo_dma_mode == ON){
                                if (USB_OTG_OUTEP(ep_idx)->DOEPDMA !=
                                    roundup((intptr_t)g_dwc2_udc.out_ep[ep_idx].xfer_buf + g_dwc2_udc.out_ep[ep_idx].actual_xfer_len, 4)) {
                                    csi_dcache_invalid_range((void *)(uint64_t)USB_OTG_OUTEP(ep_idx)->DOEPDMA,roundup(g_dwc2_udc.out_ep[ep_idx].actual_xfer_len, 64 /* ARCH_DMA_MINALIGN */));
                                    memcpy(g_dwc2_udc.out_ep[ep_idx].xfer_buf, (void *)(uint64_t)USB_OTG_OUTEP(ep_idx)->DOEPDMA,
                                        g_dwc2_udc.out_ep[ep_idx].actual_xfer_len);
                                    USB_LOG_INFO("[%s:%d] %p, %08x, %u\n", __FUNCTION__, __LINE__,
                                        g_dwc2_udc.out_ep[ep_idx].xfer_buf, USB_OTG_OUTEP(ep_idx)->DOEPDMA,
                                        g_dwc2_udc.out_ep[ep_idx].actual_xfer_len);
                                } else {
                                    csi_dcache_invalid_range( (uint64_t *)g_dwc2_udc.out_ep[ep_idx].xfer_buf,
                                                    roundup(g_dwc2_udc.out_ep[ep_idx].actual_xfer_len, 64 /* ARCH_DMA_MINALIGN */));
                                }
                            }
                            #endif
                            usbd_event_ep_out_complete_handler(ep_idx, g_dwc2_udc.out_ep[ep_idx].actual_xfer_len);
                        }
                    }

                    if (epint & USB_OTG_DOEPINT_STUP) {
                        #if CONFIG_USB_DWC2_DMA_ENABLE
                        if(fifo_dma_mode == ON){
                            csi_dcache_invalid_range( (uint64_t *)&g_dwc2_udc.setup,
                                            roundup(sizeof(g_dwc2_udc.setup), 64 /* ARCH_DMA_MINALIGN */));
                        }
                        #endif
                        usbd_event_ep0_setup_complete_handler((uint8_t *)&g_dwc2_udc.setup);
                    }
                }
                ep_intr >>= 1U;
                ep_idx++;
            }
        }
        if (gint_status & USB_OTG_GINTSTS_IEPINT) {
            ep_idx = 0U;
            ep_intr = dwc2_get_ineps_intstatus();
            while (ep_intr != 0U) {
                if ((ep_intr & 0x1U) != 0U) {
                    uint32_t DiepintReg = USB_OTG_INEP(ep_idx)->DIEPINT;
                    epint = dwc2_get_inep_intstatus(ep_idx);

                    struct dwc2_ep_state *st = &g_dwc2_udc.in_ep[ep_idx];
                    bool xfrc_handled = false;

                    /* EPDISD before XFRC: if both land in the same ISR pass, handling
                     * XFRC first would re-arm the next chunk from inside the completion
                     * callback and the flush below would then empty the TxFIFO underneath
                     * that freshly armed transfer -> PKTCNT left non-zero with an empty
                     * FIFO -> endpoint wedged for good. */
                    if ((epint & USB_OTG_DIEPINT_EPDISD) == USB_OTG_DIEPINT_EPDISD && ep_idx != 0) {
                        USB_OTG_INEP(ep_idx)->DIEPCTL &= ~(USB_OTG_DIEPCTL_EPDIS | USB_OTG_DIEPCTL_EPENA);
                        dwc2_flush_txfifo(ep_idx);
                        /* usbd_ep_close()/usbd_ep_reset() may be polling for this */
                        st->epdisd_seen = 1;
                        if (st->thread_disable) {
                            xfrc_handled = true;   /* the thread owns the ep: swallow any XFRC */
                        }
                    }

                    if ((epint & USB_OTG_DIEPINT_XFRC) == USB_OTG_DIEPINT_XFRC && !xfrc_handled) {
                        if (ep_idx == 0) {
                            g_dwc2_udc.in_ep[ep_idx].actual_xfer_len = g_dwc2_udc.in_ep[ep_idx].xfer_len - ((USB_OTG_INEP(ep_idx)->DIEPTSIZ) & USB_OTG_DIEPTSIZ_XFRSIZ);
                            g_dwc2_udc.in_ep[ep_idx].xfer_len = 0;
                            usbd_event_ep_in_complete_handler(0x80, g_dwc2_udc.in_ep[ep_idx].actual_xfer_len);

                            if (g_dwc2_udc.setup.wLength && ((g_dwc2_udc.setup.bmRequestType & USB_REQUEST_DIR_MASK) == USB_REQUEST_DIR_OUT)) {
                                /* In status, start reading setup */
                                dwc2_ep0_start_read_setup((uint8_t *)&g_dwc2_udc.setup);
                            } else if (g_dwc2_udc.setup.wLength == 0) {
                                /* In status, start reading setup */
                                dwc2_ep0_start_read_setup((uint8_t *)&g_dwc2_udc.setup);
                            }
                        } else if (!st->thread_disable) {
                            st->actual_xfer_len = st->xfer_len - ((USB_OTG_INEP(ep_idx)->DIEPTSIZ) & USB_OTG_DIEPTSIZ_XFRSIZ);
                            st->xfer_len = 0;
                            usbd_event_ep_in_complete_handler(ep_idx | 0x80, st->actual_xfer_len);
                        }
                    }
                    if ((epint & USB_OTG_DIEPINT_TXFE) == USB_OTG_DIEPINT_TXFE) {
                        dwc2_tx_fifo_empty_procecss(ep_idx);
                    }

                    USB_OTG_INEP(ep_idx)->DIEPINT = DiepintReg | epint;
                }
                ep_intr >>= 1U;
                ep_idx++;
            }
        }
        if (gint_status & USB_OTG_GINTSTS_USBRST) {
            g_dwc2_usbrst_cnt++;
            USB_OTG_GLB->GINTSTS |= USB_OTG_GINTSTS_USBRST;
            USB_OTG_DEV->DCTL &= ~USB_OTG_DCTL_RWUSIG;

            dwc2_flush_txfifo(0x10U);
            dwc2_flush_rxfifo();

            for (uint8_t i = 0U; i < USB_NUM_BIDIR_ENDPOINTS; i++) {
                if (i == 0U) {
                    USB_OTG_INEP(i)->DIEPCTL = USB_OTG_DIEPCTL_SNAK;
                    USB_OTG_OUTEP(i)->DOEPCTL = USB_OTG_DOEPCTL_SNAK;
                } else {
                    if (USB_OTG_INEP(i)->DIEPCTL & USB_OTG_DIEPCTL_EPENA) {
                        USB_OTG_INEP(i)->DIEPCTL = (USB_OTG_DIEPCTL_EPDIS | USB_OTG_DIEPCTL_SNAK);
                    } else {
                        USB_OTG_INEP(i)->DIEPCTL = 0;
                    }
                    if (USB_OTG_OUTEP(i)->DOEPCTL & USB_OTG_DOEPCTL_EPENA) {
                        USB_OTG_OUTEP(i)->DOEPCTL = (USB_OTG_DOEPCTL_EPDIS | USB_OTG_DOEPCTL_SNAK);
                    } else {
                        USB_OTG_OUTEP(i)->DOEPCTL = 0;
                    }
                }
                USB_OTG_INEP(i)->DIEPTSIZ = 0U;
                USB_OTG_INEP(i)->DIEPINT = 0xFBFFU;
                USB_OTG_OUTEP(i)->DOEPTSIZ = 0U;
                USB_OTG_OUTEP(i)->DOEPINT = 0xFBFFU;
            }
            USB_OTG_DEV->DAINTMSK |= 0x10001U;

            USB_OTG_DEV->DOEPMSK = USB_OTG_DOEPMSK_STUPM |
                                   USB_OTG_DOEPMSK_XFRCM;

            USB_OTG_DEV->DIEPMSK |= (USB_OTG_DIEPMSK_XFRCM | USB_OTG_DIEPMSK_EPDM);

            memset(&g_dwc2_udc, 0, sizeof(struct dwc2_udc));
            usbd_event_reset_handler();
            /* Start reading setup */
            dwc2_ep0_start_read_setup((uint8_t *)&g_dwc2_udc.setup);
            aos_debug_printf("=============== usb reset ===============\n");
        }
        if (gint_status & USB_OTG_GINTSTS_ENUMDNE) {
            USB_OTG_GLB->GINTSTS |= USB_OTG_GINTSTS_ENUMDNE;
            dwc2_set_turnaroundtime(SystemCoreClock, dwc2_get_devspeed());

            USB_OTG_DEV->DCTL |= USB_OTG_DCTL_CGINAK;

#if(CONFIG_USB_HS_FS_ADAPT == 1)
            if (usb_dc_enum_cb) {
                usb_dc_enum_cb();
            }
#endif

            aos_debug_printf("============ enum speed done ============\n");
        }

        if (gint_status & USB_OTG_GINTSTS_PXFR_INCOMPISOOUT) {

            daintmask = USB_OTG_DEV->DAINTMSK;
            daintmask >>= 16;

            for(ep_idx =1; ep_idx < USB_NUM_BIDIR_ENDPOINTS; ep_idx++){

                if((BIT(ep_idx) & ~daintmask) || (g_dwc2_udc.out_ep[ep_idx].ep_type != USB_ENDPOINT_TYPE_ISOCHRONOUS))
                    continue;
                if(!(USB_OTG_OUTEP(ep_idx)->DOEPCTL & USB_OTG_DOEPCTL_USBAEP))
                    continue;

                if ((USB_OTG_DEV->DSTS & (1U << 8)) != 0U) {
                    USB_OTG_OUTEP(ep_idx)->DOEPCTL |= USB_OTG_DOEPCTL_SD0PID_SEVNFRM;
                    USB_OTG_OUTEP(ep_idx)->DOEPCTL &= ~USB_OTG_DOEPCTL_SODDFRM;
                } else {
                    USB_OTG_OUTEP(ep_idx)->DOEPCTL &= ~USB_OTG_DOEPCTL_SD0PID_SEVNFRM;
                    USB_OTG_OUTEP(ep_idx)->DOEPCTL |= USB_OTG_DOEPCTL_SODDFRM;
                }
          }

            USB_OTG_GLB->GINTSTS |= USB_OTG_GINTSTS_PXFR_INCOMPISOOUT;
        }

        if (gint_status & USB_OTG_GINTSTS_IISOIXFR) {
            /* Incomplete isochronous IN: asserted at EOPF (80% of the microframe)
             * when an enabled ISO IN ep did not finish its transfer in the current
             * microframe.  With DCTL.IgnrFrmNum set (usb_dc_init) the packet simply
             * goes out on the next IN token, so all that is needed here is to
             * re-toggle the even/odd parity (vendor scheme).  Do NOT EPDIS the ep
             * from here: on cv1900b that EPDIS intermittently never completes and
             * the endpoint is wedged for good.  The real cause of the UVC stream
             * freeze -- stale data left in the TxFIFO after the core answered an
             * IN token with a ZLP -- is handled in usbd_ep_start_write(). */
            g_dwc2_iso_in_incomp_cnt++;
            daintmask = USB_OTG_DEV->DAINTMSK;

            for (ep_idx = 1; ep_idx < USB_NUM_BIDIR_ENDPOINTS; ep_idx++) {
                if ((BIT(ep_idx) & ~daintmask) ||
                    (g_dwc2_udc.in_ep[ep_idx].ep_type != USB_ENDPOINT_TYPE_ISOCHRONOUS))
                    continue;
                if (!(USB_OTG_INEP(ep_idx)->DIEPCTL & USB_OTG_DIEPCTL_USBAEP))
                    continue;

                if ((USB_OTG_DEV->DSTS & (1U << 8)) != 0U) {
                    USB_OTG_INEP(ep_idx)->DIEPCTL |= USB_OTG_DIEPCTL_SD0PID_SEVNFRM;
                    USB_OTG_INEP(ep_idx)->DIEPCTL &= ~USB_OTG_DIEPCTL_SODDFRM;
                } else {
                    USB_OTG_INEP(ep_idx)->DIEPCTL &= ~USB_OTG_DIEPCTL_SD0PID_SEVNFRM;
                    USB_OTG_INEP(ep_idx)->DIEPCTL |= USB_OTG_DIEPCTL_SODDFRM;
                }
            }
            USB_OTG_GLB->GINTSTS |= USB_OTG_GINTSTS_IISOIXFR;
        }

        if (gint_status & USB_OTG_GINTSTS_USBSUSP) {
            g_dwc2_usbsusp_cnt++;
            aos_debug_printf("[DWC2] usb suspend #%u DSTS=%08x\n", g_dwc2_usbsusp_cnt, USB_OTG_DEV->DSTS);
        #if CONFIG_USB_BULK_UVC
            usbd_event_suspend_handler();
        #endif
            USB_OTG_GLB->GINTSTS |= USB_OTG_GINTSTS_USBSUSP;
        }
        if (gint_status & USB_OTG_GINTSTS_WKUINT) {
            g_dwc2_wkup_cnt++;
            aos_debug_printf("[DWC2] usb wakeup #%u DSTS=%08x\n", g_dwc2_wkup_cnt, USB_OTG_DEV->DSTS);
        #if CONFIG_USB_BULK_UVC
            usbd_event_resume_handler();
        #endif
            USB_OTG_GLB->GINTSTS |= USB_OTG_GINTSTS_WKUINT;
        }
        #if CONFIG_USB_BULK_UVC
        if (gint_status & USB_OTG_GINTSTS_DATAFSUSP) {
            USB_LOG_ERR("USB_OTG_GINTSTS_DATAFSUSP\n");
            USB_OTG_GLB->GINTSTS |= USB_OTG_GINTSTS_DATAFSUSP;
        }
        #endif
        if (gint_status & USB_OTG_GINTSTS_OTGINT) {
            temp = USB_OTG_GLB->GOTGINT;
            if ((temp & USB_OTG_GOTGINT_SEDET) == USB_OTG_GOTGINT_SEDET) {
            } else {
            }
            USB_OTG_GLB->GOTGINT |= temp;
        }
        if (gint_status & USB_OTG_GINTSTS_SOF) {
            USB_OTG_GLB->GINTSTS |= USB_OTG_GINTSTS_SOF;
        }
    }
}
