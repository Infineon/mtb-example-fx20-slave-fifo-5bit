/***************************************************************************//**
* \file main.c
* \version 1.0
*
* Main source file of the USB 5-bit Slave FIFO application.
*
*******************************************************************************
* \copyright
* (c) (2025), Cypress Semiconductor Corporation (an Infineon company) or
* an affiliate of Cypress Semiconductor Corporation.
*
* SPDX-License-Identifier: Apache-2.0
*
* Licensed under the Apache License, Version 2.0 (the "License");
* you may not use this file except in compliance with the License.
* You may obtain a copy of the License at
*
*     http://www.apache.org/licenses/LICENSE-2.0
*
* Unless required by applicable law or agreed to in writing, software
* distributed under the License is distributed on an "AS IS" BASIS,
* WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
* See the License for the specific language governing permissions and
* limitations under the License.
*******************************************************************************/

#include "FreeRTOS.h"
#include "queue.h"
#include "task.h"
#include "cy_pdl.h"
#include <string.h>
#include "cy_usb_common.h"
#include "cy_usb_usbd.h"
#include "cy_usb_app.h"
#include "cy_debug.h"
#include "cy_usbd_version.h"
#include "cy_hbdma_version.h"
#include "cy_lvds.h"
#include "cy_gpif_header.h"
#include "timers.h"
#include "cy_fx_common.h"
#include "../app_version.h"
#include "cy_app_utils.h"
#include "cybsp.h"


/* Select SCB interface used for UART based logging. */
#define LOGGING_SCB             (SCB1)
#define LOGGING_SCB_IDX         (1)
#define DEBUG_LEVEL             (3u)

#if DEBUG_INFRA_EN
/* Debug log related initilization */
#define LOGBUF_SIZE (1024u)
uint8_t logBuff[LOGBUF_SIZE];
cy_stc_debug_config_t dbgCfg = {
    .pBuffer         = logBuff,
    .traceLvl        = DEBUG_LEVEL,
    .bufSize         = LOGBUF_SIZE,
#if USBFS_LOGS_ENABLE
    .dbgIntfce       = CY_DEBUG_INTFCE_USBFS_CDC,
#else
    .dbgIntfce       = CY_DEBUG_INTFCE_UART_SCB1,
#endif/* USBFS_LOGS_ENABLE */
    .printNow        = true
};

TaskHandle_t printLogTaskHandle;
#endif /* DEBUG_INFRA_EN */


/* Global variables associated with USB setup. */
cy_stc_usbss_cal_ctxt_t ssCalCtxt;
cy_stc_usb_cal_ctxt_t hsCalCtxt;

/* Global variables associated with High BandWidth DMA setup. */
cy_stc_hbdma_context_t HBW_DrvCtxt;     /* High BandWidth DMA driver context. */
cy_stc_hbdma_dscr_list_t HBW_DscrList;  /* High BandWidth DMA descriptor free list. */
cy_stc_hbdma_buf_mgr_t HBW_BufMgr;      /* High BandWidth DMA buffer manager. */
cy_stc_hbdma_mgr_context_t HBW_MgrCtxt; /* High BandWidth DMA manager context. */

/* Global variables associated with LVDS setup. */
cy_stc_lvds_context_t lvdsContext;

/* CPU DMA register pointers. */
DMAC_Type *pCpuDmacBase;
DW_Type *pCpuDw0Base, *pCpuDw1Base;

cy_stc_usb_usbd_ctxt_t usbdCtxt;
cy_stc_usb_app_ctxt_t appCtxt;

extern const uint8_t CyFxUSB30DeviceDscr[];
extern const uint8_t CyFxUSBBOSDscr[];
extern const uint8_t CyFxUSBDeviceQualDscr[];
extern const uint8_t CyFxUSBSSConfigDscr[];
extern const uint8_t CyFxUSBStringLangIDDscr[];
extern const uint8_t CyFxUSBManufactureDscr[];
extern const uint8_t CyFxUSBProductDscr[];
extern const uint8_t CyFxUSB20DeviceDscr[];
extern const uint8_t CyFxUSBHSConfigDscr[];
extern const uint8_t CyFxUSBFSConfigDscr[];

extern void xPortPendSVHandler(void);
extern void xPortSysTickHandler(void);
extern void vPortSVCHandler(void);

extern void Cy_App_MakeConfigDescriptor(void);

/*****************************************************************************
 * Function Name: vPortSetupTimerInterrupt
 *****************************************************************************
 * \brief
 *  Setup FreeRTOS system timer interrupt and exception vectors
 *
 * Parameters:
 *  None
 *
 * Return:
 *  void
 *****************************************************************************/
void vPortSetupTimerInterrupt(void)
{
    /* Register the exception vectors. */
    Cy_SysInt_SetVector(PendSV_IRQn, xPortPendSVHandler);
    Cy_SysInt_SetVector(SVCall_IRQn, vPortSVCHandler);
    Cy_SysInt_SetVector(SysTick_IRQn, xPortSysTickHandler);

    /* Start the SysTick timer with a period of 1 ms. */
    Cy_SysTick_SetClockSource(CY_SYSTICK_CLOCK_SOURCE_CLK_CPU);
    Cy_SysTick_SetReload(Cy_SysClk_ClkFastGetFrequency()/1000U);
    Cy_SysTick_Clear();
    Cy_SysTick_Enable();
}
/*****************************************************************************
 * Function Name: Cy_VbusDetGpio_ISR
 *****************************************************************************
 * Summary
 *  Interrupt handler for the Vbus detect GPIO transition detection.
 *
 * Parameters:
 *  None
 *
 * Return:
 *  void
 ****************************************************************************/
static void Cy_VbusDetGpio_ISR(void)
{
    BaseType_t xHigherPriorityTaskWoken;
    cy_stc_usbd_app_msg_t xMsg;

    /* Send VBus changed message to the task thread. */
    xMsg.type = CY_USB_VBUS_CHANGE_INTR;
    xQueueSendFromISR(appCtxt.AppMsgQueue, &(xMsg), &(xHigherPriorityTaskWoken));

    /* Remember that VBus change has happened and disable the interrupt. */
    appCtxt.vbusChangeIntr = true;
    Cy_GPIO_SetInterruptMask(VBUS_DETECT_GPIO_PORT, VBUS_DETECT_GPIO_PIN, 0);
}
#if DEBUG_INFRA_EN
/*****************************************************************************
 * Function Name: PrintTaskHandler
 *****************************************************************************
 * \brief
 *  Debug task handler to print log messages to the output console
 *
 * Parameters:
 *  \param pTaskParam
 *  Task parameter (unused)
 *
 * Return:
 *  void
 *****************************************************************************/
void PrintTaskHandler(void *pTaskParam)
{
    while (1)
    {
        /* Print any pending logs to the output console. */
        Cy_Debug_PrintLog();

        /* Put the thread to sleep for 5 ms */
        vTaskDelay(pdMS_TO_TICKS(5));
    }
}
#endif /* DEBUG_INFRA_EN */

/*****************************************************************************
 * Function Name: Cy_LVDS_GpifEventCb
 *****************************************************************************
 * \brief
 *  GPIF error callback function
 *
 * Parameters:
 * \param smNo
 * state machine number
 *
 * \param gpifEvent
 * GPIF event
 *
 * \param cntxt
 * app context
 *
 * Return:
 *  void
 ****************************************************************************/
void Cy_LVDS_GpifEventCb(uint8_t smNo, cy_en_lvds_gpif_event_type_t gpifEvent, void *cntxt)
{
    DBG_APP_INFO("Cy_LVDS_GpifEventCb\r\n");
}


/*****************************************************************************
 * Function Name: Cy_LVDS_PhyEventCb
 *****************************************************************************
 * \brief
 *  LVDS PHY callback function
 *
 * Parameters:
 * \param smNo
 * state machine number
 *
 * \param phyEvent
 * LVDS/LVCMOS PHY event
 *
 * \param cntxt
 * app context
 *
 * Return:
 *  void
 ****************************************************************************/
void Cy_LVDS_PhyEventCb(uint8_t smNo, cy_en_lvds_phy_events_t phyEvent, void *cntxt)
{
    if(phyEvent == CY_LVDS_PHY_L1_EXIT)
    {
        if(smNo == 0)
        {
           DBG_APP_INFO("P0_L1_Exit\r\n");
        }
        else
        {
           DBG_APP_INFO("P1_L1_Exit\r\n");
        }
    }
    if(phyEvent == CY_LVDS_PHY_L1_ENTRY)
    {
        if(smNo == 0)
        {
            DBG_APP_INFO("P0_L1_Entry\r\n");
        }
        else
        {
            DBG_APP_INFO("P1_L1_Entry\r\n");
        }
    }
    if(phyEvent == CY_LVDS_PHY_L3_ENTRY)
    {
        if(smNo == 0)
        {
            DBG_APP_INFO("P0_L3_Entry\r\n");
        }
        else
        {
            DBG_APP_INFO("P1_L3_Entry\r\n");
        }
    }
}

/*****************************************************************************
 * Function Name: Cy_LVDS_LowPowerEventCb
 *****************************************************************************
 * \brief
 *  LVDS Low Power callback function
 *
 * Parameters:
 * \param lowPowerEvent
 * low power event
 *
 * \param cntxt
 * app context
 *
 * Return:
 *  void
 *****************************************************************************/
void Cy_LVDS_LowPowerEventCb(cy_en_lvds_low_power_events_t lowPowerEvent, void *cntxt)
{
    if(lowPowerEvent == CY_LVDS_LOW_POWER_LNK0_L3_EXIT)
    {
        DBG_APP_INFO("P0_L3_Exit\r\n");
    }
    if(lowPowerEvent == CY_LVDS_LOW_POWER_LNK1_L3_EXIT)
    {
        DBG_APP_INFO("P1_L3_Exit\r\n");
    }
}

/*****************************************************************************
 * Function Name: Cy_LVDS_GpifErrorCb
 *****************************************************************************
 * \brief
 *  GPIF error callback function
 *
 * Parameters:
 * \param smNo
 * state machine number
 *
 * \param gpifError
 * GPIF error
 *
 * \param cntxt
 * app context
 *
 * Return:
 *  void
 ****************************************************************************/
void Cy_LVDS_GpifErrorCb(uint8_t smNo, cy_en_lvds_gpif_error_t gpifError, void *cntxt)
{
    switch (gpifError)
    {
        case CY_LVDS_GPIF_ERROR_IN_ADDR_OVER_WRITE:
        LOG_ERROR("CY_LVDS_GPIF_ERROR_IN_ADDR_OVER_WRITE\n\r");
        break;

        case CY_LVDS_GPIF_ERROR_EG_ADDR_NOT_VALID:
        LOG_ERROR("CY_LVDS_GPIF_ERROR_EG_ADDR_NOT_VALID\n\r");
        break;

        case CY_LVDS_GPIF_ERROR_DMA_DATA_RD_ERROR:
        LOG_ERROR("CY_LVDS_GPIF_ERROR_DMA_DATA_RD_ERROR\n\r");
        break;

        case CY_LVDS_GPIF_ERROR_DMA_DATA_WR_ERROR:
        LOG_ERROR("CY_LVDS_GPIF_ERROR_DMA_DATA_WR_ERROR\n\r");
        break;

        case CY_LVDS_GPIF_ERROR_DMA_ADDR_RD_ERROR:
        LOG_ERROR("CY_LVDS_GPIF_ERROR_DMA_DATA_WR_ERROR\n\r");
        break;

        case CY_LVDS_GPIF_ERROR_DMA_ADDR_WR_ERROR:
        LOG_ERROR("CY_LVDS_GPIF_ERROR_DMA_ADDR_WR_ERROR\n\r");
        break;

        case CY_LVDS_GPIF_ERROR_INVALID_STATE_ERROR:
        LOG_ERROR("CY_LVDS_GPIF_ERROR_INVALID_STATE_ERROR\n\r");
        break;
    }
}

/*****************************************************************************
 * Function Name: Cy_LVDS_GpifThreadErrorCb
 *****************************************************************************
 * \brief
 *  GPIF thread error callback function
 *
 * Parameters:
 * \param ThNo
 * thread number
 *
 * \param ThError
 * thread error
 *
 * \param cntxt
 * app context
 *
 * Return:
 *  void
 ****************************************************************************/
void Cy_LVDS_GpifThreadErrorCb(cy_en_lvds_gpif_thread_no_t ThNo, cy_en_lvds_gpif_thread_error_t ThError, void *cntxt)
{
    switch (ThNo)
    {
        case CY_LVDS_GPIF_THREAD_0:
        case CY_LVDS_GPIF_THREAD_1:
        switch (ThError)
        {
            case CY_LVDS_GPIF_THREAD_DIR_ERROR:
            LOG_ERROR("CY_LVDS_GPIF_THREAD_DIR_ERROR\n\r");
            break;

            case CY_LVDS_GPIF_THREAD_WR_OVERFLOW:
            LOG_ERROR("CY_LVDS_GPIF_THREAD_WR_OVERFLOW\n\r");
            break;

            case CY_LVDS_GPIF_THREAD_RD_UNDERRUN:
            LOG_ERROR("CY_LVDS_GPIF_THREAD_RD_UNDERRUN\n\r");
            break;

            case CY_LVDS_GPIF_THREAD_SCK_ACTIVE:
            DBG_APP_INFO("CY_LVDS_GPIF_THREAD_SCK_ACTIVE\n\r");
            break;

            case CY_LVDS_GPIF_THREAD_ADAP_OVERFLOW:
            LOG_ERROR("CY_LVDS_GPIF_THREAD_ADAP_OVERFLOW\n\r");
            break;

            case CY_LVDS_GPIF_THREAD_ADAP_UNDERFLOW:
            LOG_ERROR("CY_LVDS_GPIF_THREAD_ADAP_UNDERFLOW\n\r");
            break;

            case CY_LVDS_GPIF_THREAD_READ_FORCE_END:
            LOG_ERROR("CY_LVDS_GPIF_THREAD_READ_FORCE_END\n\r");
            break;

            case CY_LVDS_GPIF_THREAD_READ_BURST_ERR:
            LOG_ERROR("CY_LVDS_GPIF_THREAD_READ_BURST_ERR\n\r");
            break;
        }
        break;

        default:
            break;
    }
}

cy_stc_lvds_app_cb_t cb =
{
    .gpif_events = Cy_LVDS_GpifEventCb,
    .gpif_error = Cy_LVDS_GpifErrorCb,
    .gpif_thread_error = Cy_LVDS_GpifThreadErrorCb,
    .gpif_thread_event = NULL,
    .phy_events = Cy_LVDS_PhyEventCb,
    .low_power_events   = Cy_LVDS_LowPowerEventCb
};


/*****************************************************************************
 * Function Name: Cy_App_InitLvdsInterface
 *****************************************************************************
 * Summary
 *  Initialize the LVDS interface. Currently, only the SIP #0 is being initialized
 *  and configured to allow transfers into the HBW SRAM through DMA.
 *
 * Parameters:
 *  None
 *
 * Return:
 *  void
 ****************************************************************************/
void Cy_App_InitLvdsInterface(void)
{

    Cy_LVDS_SetInterruptMask(LVDSSS_LVDS, LVDSSS_LVDS_LVDS_INTR_WD0_LNK0_TRAINING_DONE_Msk | LVDSSS_LVDS_LVDS_INTR_WD0_LNK1_TRAINING_DONE_Msk|
                                            LVDSSS_LVDS_LVDS_INTR_WD0_LNK0_TRAINING_BLK_DETECTED_Msk | LVDSSS_LVDS_LVDS_INTR_WD0_LNK1_TRAINING_BLK_DETECTED_Msk |
                                            LVDSSS_LVDS_LVDS_INTR_WD0_LNK0_TRAINING_BLK_DET_FAILD_Msk | LVDSSS_LVDS_LVDS_INTR_WD0_LNK1_TRAINING_BLK_DET_FAILD_Msk|
                                            LVDSSS_LVDS_LVDS_INTR_WD0_LNK0_L1_ENTRY_Msk | LVDSSS_LVDS_LVDS_INTR_WD0_LNK1_L1_ENTRY_Msk |
                                            LVDSSS_LVDS_LVDS_INTR_WD0_LNK0_L1_EXIT_Msk | LVDSSS_LVDS_LVDS_INTR_WD0_LNK1_L1_EXIT_Msk |
                                            LVDSSS_LVDS_LVDS_INTR_WD0_LNK0_L3_ENTRY_Msk | LVDSSS_LVDS_LVDS_INTR_WD0_LNK1_L3_ENTRY_Msk | LVDSSS_LVDS_LVDS_INTR_WD0_PHY_LINK0_INTERRUPT_Msk |
                                            LVDSSS_LVDS_LVDS_INTR_WD0_PHY_LINK1_INTERRUPT_Msk | LVDSSS_LVDS_LVDS_INTR_WD0_THREAD0_ERR_Msk | LVDSSS_LVDS_LVDS_INTR_WD0_THREAD1_ERR_Msk |
                                            LVDSSS_LVDS_LVDS_INTR_WD0_THREAD2_ERR_Msk | LVDSSS_LVDS_LVDS_INTR_WD0_THREAD3_ERR_Msk | LVDSSS_LVDS_LVDS_INTR_MASK_WD0_GPIF0_INTERRUPT_Msk);
    Cy_LVDS_RegisterCallback(LVDSSS_LVDS, &cb, &lvdsContext,&appCtxt);

    Cy_LVDS_Init(LVDSSS_LVDS, 0, &lvds_config, &lvdsContext);
   
    /*Map all threads to the default sockets*/
    Cy_LVDS_GpifThreadConfig(LVDSSS_LVDS, 0,0,0,0,0);
    Cy_LVDS_GpifThreadConfig(LVDSSS_LVDS, 1,1,0,0,0);
    Cy_LVDS_GpifThreadConfig(LVDSSS_LVDS, 2,0,0,0,0);
    Cy_LVDS_GpifThreadConfig(LVDSSS_LVDS, 3,1,0,0,0);

    Cy_LVDS_Enable(LVDSSS_LVDS);
    
    Cy_LVDS_GpifSMStart(LVDSSS_LVDS, 0, 0, 0x8);
}

/*****************************************************************************
 * Function Name: LVDS_ISR
 ******************************************************************************
 * Summary:
 *  Handler for LVDS Interrupts.
 *
 * Parameters:
 *  None
 *
 * Return:
 *  None
 *****************************************************************************/

void LVDS_ISR(void)
{
    Cy_LVDS_IrqHandler(LVDSSS_LVDS, &lvdsContext);
}

/*****************************************************************************
 * Function Name: LvdsPort0Dma_ISR
 *****************************************************************************
 * \brief
 *  LVDS Port 0 DMA interrupt service routine
 *
 * Parameters:
 *  None
 *
 * Return:
 *  void
 *****************************************************************************/
void LvdsPort0Dma_ISR(void)
{
    /* Call the HBDMA interrupt handler with the appropriate adapter ID. */
    Cy_HBDma_HandleInterrupts(&HBW_DrvCtxt, CY_HBDMA_ADAP_LVDS_0);
    portYIELD_FROM_ISR(true);
}

/*****************************************************************************
 * Function Name: LvdsPort1Dma_ISR
 *****************************************************************************
 * \brief
 *  LVDS Port 1 DMA interrupt service routine
 *
 * Parameters:
 *  None
 *
 * Return:
 *  void
 *****************************************************************************/
void LvdsPort1Dma_ISR(void)
{
    /* Call the HBDMA interrupt handler with the appropriate adapter ID. */
    Cy_HBDma_HandleInterrupts(&HBW_DrvCtxt, CY_HBDMA_ADAP_LVDS_1);
    portYIELD_FROM_ISR(true);
}

/*****************************************************************************
 * Function Name: UsbSS_ISR
 *****************************************************************************
 * \brief
 *  USB SuperSpeed interrupt service routine
 *
 * Parameters:
 *  None
 *
 * Return:
 *  void
 *****************************************************************************/
void UsbSS_ISR(void)
{
    /* Call the USB32DEV interrupt handler. */
    Cy_USBSS_Cal_IntrHandler(&ssCalCtxt);
}

/*****************************************************************************
 * Function Name: UsbIngressDma_ISR
 *****************************************************************************
 * \brief
 *  USB ingress DMA interrupt service routine
 *
 * Parameters:
 *  None
 *
 * Return:
 *  void
 *****************************************************************************/
void UsbIngressDma_ISR(void)
{
    /* Call the HBDMA interrupt handler with the appropriate adapter ID. */
    Cy_HBDma_HandleInterrupts(&HBW_DrvCtxt, CY_HBDMA_ADAP_USB_IN);
    portYIELD_FROM_ISR(true);
}

/*****************************************************************************
 * Function Name: UsbEgressDma_ISR
 *****************************************************************************
 * \brief
 *  USB egress DMA interrupt service routine
 *
 * Parameters:
 *  None
 *
 * Return:
 *  void
 *****************************************************************************/
void UsbEgressDma_ISR(void)
{
    /* Call the HBDMA interrupt handler with the appropriate adapter ID. */
    Cy_HBDma_HandleInterrupts(&HBW_DrvCtxt, CY_HBDMA_ADAP_USB_EG);
    portYIELD_FROM_ISR(true);
}

/*****************************************************************************
 * Function Name: UsbHS_ISR
 *****************************************************************************
 * \brief
 *  USB High Speed interrupt service routine
 *
 * Parameters:
 *  None
 *
 * Return:
 *  void
 *****************************************************************************/
void UsbHS_ISR(void)
{
#if FREERTOS_ENABLE
    if (Cy_USBHS_Cal_IntrHandler(&hsCalCtxt))
    {
        portYIELD_FROM_ISR(true);
    }
#else
    Cy_USBHS_Cal_IntrHandler(&hsCalCtxt);
#endif /* FREERTOS_ENABLE */
}


/*****************************************************************************
 * Function Name: InEpDma_ISR
 *****************************************************************************
 * \brief
 *  USB IN endpoint DMA interrupt service routine
 *
 * Parameters:
 *  endpNum: USB endpoint number
 *
 * Return:
 *  void
 *****************************************************************************/
void InEpDma_ISR (uint8_t endpNum)
{
    Cy_HBDma_Mgr_HandleDW1Interrupt(appCtxt.pHbDmaMgrCtxt);
    portYIELD_FROM_ISR(true);
}


/*****************************************************************************
 * Function Name: OutEpDma_ISR
 *****************************************************************************
 * \brief
 *  Output endpoint DMA interrupt service routine
 *
 * Parameters:
 *  endpNum: USB endpoint number
 *
 * Return:
 *  void
 *****************************************************************************/
void OutEpDma_ISR (uint8_t endpNum)
{
    Cy_HBDma_Mgr_HandleDW0Interrupt(appCtxt.pHbDmaMgrCtxt);
    portYIELD_FROM_ISR(true);
}


/*****************************************************************************
 * Function Name: PrintVersionInfo
 *****************************************************************************
 * \brief
 *  Function to print version information to UART console
 *
 * Parameters:
 *  type: Type of version string
 *  version: Version number including major, minor, patch and build number
 *
 * Return:
 *  void
 *****************************************************************************/
void PrintVersionInfo(const char *type, uint32_t version)
{
    char tString[32];
    uint16_t vBuild;
    uint8_t vMajor, vMinor, vPatch;
    uint8_t typeLen = strlen(type);

    vMajor = (version >> 28U);
    vMinor = ((version >> 24U) & 0x0FU);
    vPatch = ((version >> 16U) & 0xFFU);
    vBuild = (uint16_t)(version & 0xFFFFUL);

    memcpy(tString, type, typeLen);
    tString[typeLen++] = '0' + (vMajor / 10);
    tString[typeLen++] = '0' + (vMajor % 10);
    tString[typeLen++] = '.';
    tString[typeLen++] = '0' + (vMinor / 10);
    tString[typeLen++] = '0' + (vMinor % 10);
    tString[typeLen++] = '.';
    tString[typeLen++] = '0' + (vPatch / 10);
    tString[typeLen++] = '0' + (vPatch % 10);
    tString[typeLen++] = '.';
    tString[typeLen++] = '0' + (vBuild / 1000);
    tString[typeLen++] = '0' + ((vBuild % 1000) / 100);
    tString[typeLen++] = '0' + ((vBuild % 100) / 10);
    tString[typeLen++] = '0' + (vBuild % 10);
    tString[typeLen++] = '\r';
    tString[typeLen++] = '\n';
    tString[typeLen] = 0;

    DBG_APP_INFO("%s", tString);
}

/*******************************************************************************
* Function Name: UsbCalTimer_ISR
****************************************************************************//**
*
* Handler for TCPWM timer expiry interrupt. Invoke the CAL layer API
* to handle the event.
*
* \param void
* \return void
*******************************************************************************/

void UsbCalTimer_ISR(void)
{
    Cy_USBSS_Cal_TimerISR(&ssCalCtxt);
#if FREERTOS_ENABLE
    portYIELD_FROM_ISR(true);
#endif /* FREERTOS_ENABLE */
}

/*******************************************************************************
 * Function name: Cy_Fx3g2_InitPeripheralClocks
 ****************************************************************************//**
 *
 * Function used to enable clocks to different peripherals on the FX10/FX20 device.
 *
 * \param adcClkEnable
 * Whether to enable clock to the ADC in the USBSS block.
 *
 * \param usbfsClkEnable
 * Whether to enable bus reset detect clock input to the USBFS block.
 *
 *******************************************************************************/
void Cy_Fx3g2_InitPeripheralClocks (
        bool adcClkEnable,
        bool usbfsClkEnable)
{
    if (adcClkEnable) {
        /* Divide PERI clock at 75 MHz by 75 to get 1 MHz clock using 16-bit divider #1. */
        Cy_SysClk_PeriphSetDivider(CY_SYSCLK_DIV_16_BIT, 1, 74);
        Cy_SysClk_PeriphEnableDivider(CY_SYSCLK_DIV_16_BIT, 1);
        Cy_SysLib_DelayUs(10U);
        Cy_SysClk_PeriphAssignDivider(PCLK_LVDS2USB32SS_CLOCK_SAR, CY_SYSCLK_DIV_16_BIT, 1);
    }

    if (usbfsClkEnable) {
        /* Divide PERI clock at 75 MHz by 750 to get 100 KHz clock using 16-bit divider #2. */
        Cy_SysClk_PeriphSetDivider(CY_SYSCLK_DIV_16_BIT, 2, 749);
        Cy_SysClk_PeriphEnableDivider(CY_SYSCLK_DIV_16_BIT, 2);
        Cy_SysLib_DelayUs(10U);
        Cy_SysClk_PeriphAssignDivider(PCLK_USB_CLOCK_DEV_BRS, CY_SYSCLK_DIV_16_BIT, 2);
    }
}


void Cy_App_Interrupts_Init(void)
{
    cy_stc_sysint_t intrCfg;

    /* Register the LVDS ISR and enable the interrupt for LVDS. */
    intrCfg.intrSrc = lvds2usb32ss_lvds_int_o_IRQn;
    intrCfg.intrPriority = 6;
    Cy_SysInt_Init(&intrCfg, LVDS_ISR);
    NVIC_EnableIRQ(intrCfg.intrSrc);

    /* Register the ISR and enable the interrupt for SIP0 DMA adapter. */
    intrCfg.intrSrc = lvds2usb32ss_lvds_dma_adap0_int_o_IRQn;
    intrCfg.intrPriority = 3;
    Cy_SysInt_Init(&intrCfg, &LvdsPort0Dma_ISR);
    NVIC_EnableIRQ(intrCfg.intrSrc);

    /* Register the ISR and enable the interrupt for SIP1 DMA adapter. */
    intrCfg.intrSrc = lvds2usb32ss_lvds_dma_adap1_int_o_IRQn;
    intrCfg.intrPriority = 3;
    Cy_SysInt_Init(&intrCfg, &LvdsPort1Dma_ISR);
    NVIC_EnableIRQ(intrCfg.intrSrc);

    /* Register the USBSS ISR and enable the interrupt. */
    intrCfg.intrSrc = lvds2usb32ss_usb32_int_o_IRQn;
    intrCfg.intrPriority = 4;
    Cy_SysInt_Init(&intrCfg, &UsbSS_ISR);
    NVIC_EnableIRQ(intrCfg.intrSrc);

    intrCfg.intrSrc = lvds2usb32ss_usb32_wakeup_int_o_IRQn;
    intrCfg.intrPriority = 4;
    Cy_SysInt_Init(&intrCfg, &UsbSS_ISR);
    NVIC_EnableIRQ(intrCfg.intrSrc);

    /* ISR for the USB Ingress DMA adapter */
    intrCfg.intrSrc = lvds2usb32ss_usb32_ingrs_dma_int_o_IRQn;
    intrCfg.intrPriority = 3;
    Cy_SysInt_Init(&intrCfg, &UsbIngressDma_ISR);
    NVIC_EnableIRQ(intrCfg.intrSrc);

/* ISR for the USB Egress DMA adapter */
    intrCfg.intrSrc = lvds2usb32ss_usb32_egrs_dma_int_o_IRQn;
    intrCfg.intrPriority = 3;
    Cy_SysInt_Init(&intrCfg, &UsbEgressDma_ISR);
    NVIC_EnableIRQ(intrCfg.intrSrc);

/* Register ISR for and enable USBHS Interrupt. */
    intrCfg.intrSrc      = usbhsdev_interrupt_u2d_active_o_IRQn;
    intrCfg.intrPriority = 4;
    Cy_SysInt_Init(&intrCfg, UsbHS_ISR);
    NVIC_EnableIRQ(intrCfg.intrSrc);
    
    /* Register ISR and enable TCPWM interrupts */
    intrCfg.intrSrc = CY_USBSS_CAL_TCPWM_INTERRUPT;
    intrCfg.intrPriority = 7;
    Cy_SysInt_Init(&intrCfg, &UsbCalTimer_ISR);
    NVIC_EnableIRQ(intrCfg.intrSrc);
       
    /* Register edge detect interrupt for Vbus detect GPIO. */
    intrCfg.intrSrc = VBUS_DETECT_GPIO_INTR;
    intrCfg.intrPriority = 7;
    Cy_SysInt_Init(&intrCfg, Cy_VbusDetGpio_ISR);
    NVIC_EnableIRQ(intrCfg.intrSrc); 

    /* Unlock and then disable the watchdog. */
    Cy_WDT_Unlock();
    Cy_WDT_Disable();

    __set_BASEPRI(0);

    /* Enable interrupts. */
    __enable_irq ();
}

/*
 * Notes on DMA Buffer RAM Usage:
 * 1. The initial part of the buffer RAM is reserved for the descriptors used by the DMA manager.
 *    The space used for this is reserved using the gHbDmaDescriptorSpace array which is placed
 *    in a section named ".hbDmaDescriptor". This array should have a minimum size of 8192 (8 KB)
 *    and has a default size allocation of 16384 bytes (16 KB). No other data should be placed
 *    in this section.
 *
 * 2. The descriptor region is followed by RW data structures which are placed in the ".descSection".
 *    Only data members placed in this section will be initialized during the firmware load
 *    process.
 *
 * 3. The ".descSection" is followed by the ".hbBufSection" which will hold data structures
 *    which do not need to be explicitly initialized (equivalent of ".bss" section).
 *
 * 4. This is followed by the ".hbDmaBufferHeap" section which will be used to allocate all
 *    the DMA buffers from. The gHbDmaBufferHeap array represents the memory region which will
 *    be given to the DMA buffer manager to allocate buffers from and can be sized based on the
 *    available memory. No other data or variables should be placed in this section.
 *
 * Any pre-initialized data which is to be placed in the High BandWidth Buffer RAM should be
 * added to the ".descSection". Any non-initialized data which is to be placed in the High
 * BandWidth Buffer RAM should be added to the ".hbBufSection".
 */

/* Region of 16 KB reserved for High BandWidth DMA descriptors. */
static __attribute__ ((section(".hbDmaDescriptor"), used)) uint32_t gHbDmaDescriptorSpace[CY_HBDMA_TOTAL_DSCR_SIZE / 4];

/* Region of 896 KB reserved for DMA buffer heap. */
/*
 * Note: Since this application requires a large amount of buffer RAM, it is only supported on parts
 * that support 1 MB of DMA buffer RAM.
 */
static __attribute__ ((section(".hbDmaBufferHeap"), used)) uint32_t gHbDmaBufferHeap[CY_HBDMA_BUF_HEAP_SIZE / 4];

/*****************************************************************************
 * Function Name: Cy_InitHbDma
 *****************************************************************************
 * Summary
 *  Initialize HBDMA block
 *
 * Parameters:
 *  None
 *
 * Return:
 *  void
 ****************************************************************************/
bool Cy_App_HBDma_Init(void)
{
    cy_en_hbdma_status_t drvstat;
    cy_en_hbdma_mgr_status_t mgrstat;

    /* Initialize the HBW DMA driver layer. */
    drvstat = Cy_HBDma_Init(LVDSSS_LVDS, USB32DEV, &HBW_DrvCtxt, 0, 0);
    if (drvstat != CY_HBDMA_SUCCESS)
    {
        return false;
    }

    /* Verify that gHbDmaDescriptorSpace is located at the base of the DMA buffer SRAM. */
    if ((uint32_t)gHbDmaDescriptorSpace != CY_HBW_SRAM_BASE_ADDR) {
        DBG_APP_ERR("High BandWidth DMA descriptors not placed at the correct address\r\n");
        return false;
    }

    /* Setup a HBW DMA descriptor list using the space reserved in gHbDmaDescriptorSpace. */
    mgrstat = Cy_HBDma_DscrList_Create(&HBW_DscrList, sizeof(gHbDmaDescriptorSpace) / 16);
    if (mgrstat != CY_HBDMA_MGR_SUCCESS)
    {
        return false;
    }

    /* Initialize the DMA buffer manager to use the gHbDmaBufferHeap region. */
    mgrstat = Cy_HBDma_BufMgr_Create(&HBW_BufMgr, (uint32_t *)gHbDmaBufferHeap, sizeof(gHbDmaBufferHeap));
    if (mgrstat != CY_HBDMA_MGR_SUCCESS)
    {
        return false;
    }

    /* Initialize the HBW DMA channel manager. */
    mgrstat = Cy_HBDma_Mgr_Init(&HBW_MgrCtxt, &HBW_DrvCtxt, &HBW_DscrList, &HBW_BufMgr);
    if (mgrstat != CY_HBDMA_MGR_SUCCESS)
    {
        return false;
    }
    
    /* Register the USB stack context with the HBW DMA manager. */
    Cy_HBDma_Mgr_RegisterUsbContext(&HBW_MgrCtxt, &usbdCtxt);
    
    /* Specify that DMA clock should be set to 240 MHz once USB 3.x connection is active. */
    Cy_USBD_SetDmaClkFreq(&usbdCtxt, CY_HBDMA_CLK_240_MHZ);
    
    /* Enable stall cycles between back-to-back AHB accesses to high bandwidth RAM. */
    MAIN_REG->CTRL = (MAIN_REG->CTRL & 0xF00FFFFFUL) | 0x09900000UL;

    return true;
}


/*****************************************************************************
 * Function Name: Cy_OnResetUser(void)
 ******************************************************************************
 * Summary:
 *  Init function which is executed before the load regions in RAM are updated.
 *  The High BandWidth subsystem needs to be enable here to allow variables
 *  placed in the High BandWidth SRAM to be updated.
 *
 * Parameters:
 *  void
 *
 * Return:
 *  void
 *****************************************************************************/
void Cy_OnResetUser(void)
{
    Cy_UsbFx_OnResetInit();
}


void Cy_App_Device_Init(void)
{
    /* Initialize the PDL driver library and set the clock variables. */
    Cy_PDL_Init (&cy_deviceIpBlockCfgFX3G2);

    /* Initialise clock, peripherals and pins for the Board Support Package (BSP)*/
    cybsp_init();
    
    Cy_Fx3g2_InitPeripheralClocks(true, true);

    /* Initialize and register ISRs for the device. */
    Cy_App_Interrupts_Init();
}


void Cy_App_Debug_Init(void)
{
#if DEBUG_INFRA_EN
#if (!USBFS_LOGS_ENABLE)
    InitUart(LOGGING_SCB_IDX);
    Cy_Debug_LogInit(&dbgCfg);
#else
    /* Delay added to give sufficient time for USBFS debug to be enabled */
    Cy_Debug_LogInit(&dbgCfg);
    Cy_SysLib_Delay(500);
#endif /* (!USBFS_LOGS_ENABLE) */
    Cy_Debug_AddToLog(1, "***FX20: 5-bit Slave FIFO Application***\r\n");

    /* Print application, USBD stack and HBDMA version information. */
    PrintVersionInfo("APP_VERSION: ", APP_VERSION_NUM);
    PrintVersionInfo("USBD_VERSION: ", USBD_VERSION_NUM);
    PrintVersionInfo("HBDMA_VERSION: ", HBDMA_VERSION_NUM);

    /* Create task for printing logs and check status. */
    xTaskCreate(PrintTaskHandler, "PrintLogTask", 512, NULL, 5, &printLogTaskHandle);
#endif /* DEBUG_INFRA_EN */
    
/*
     * Routing of debug pins for monitoring:
     * DDFT0      (P11.0): NONE
     * DDFT1      (P11.1): NONE
     * GPIO_DDFT0 (P9.2) : NONE
     * GPIO_DDFT1 (P9.3) : NONE
     */
    bool dftStatus = Cy_UsbFx_SelectDFTFunctions(CY_FX_DBG_FUNC_NONE, 
            CY_FX_DBG_FUNC_NONE,
            CY_FX_DBG_FUNC_NONE,
            CY_FX_DBG_FUNC_NONE,
            CY_FX_DBG_FUNC_NONE,
            CY_FX_DBG_FUNC_NONE);
    ASSERT_NON_BLOCK(true == dftStatus, dftStatus);
#if ENABLE_USB_EVENT_LOGS
    Cy_App_InitUsbEventLogs(&usbdCtxt);
#endif
}

void Cy_App_Init_Contexts(void)
{
    memset((uint8_t *)&appCtxt, 0, sizeof(appCtxt));
    memset((uint8_t *)&ssCalCtxt, 0, sizeof(ssCalCtxt));
    memset((uint8_t *)&hsCalCtxt, 0, sizeof(hsCalCtxt));
    memset((uint8_t *)&usbdCtxt, 0, sizeof(usbdCtxt));

    pCpuDmacBase = ((DMAC_Type *)DMAC_BASE);
    pCpuDw0Base = ((DW_Type *)DW0_BASE);
    pCpuDw1Base = ((DW_Type *)DW1_BASE);
    /* Store IP base address in CAL context. */
    ssCalCtxt.regBase = USB32DEV;
    hsCalCtxt.pCalBase = MXS40USBHSDEV_USBHSDEV;
    hsCalCtxt.pPhyBase = MXS40USBHSDEV_USBHSPHY;
}

void Cy_App_USB_Descriptor_Init(void)
{
    /* Create the configuration descriptor with the required number of endpoints. */
    Cy_App_MakeConfigDescriptor();

    /* Register USB descriptors with the stack. */
    Cy_USBD_SetDscr(&usbdCtxt, CY_USB_SET_SS_DEVICE_DSCR, 0, (uint8_t *)CyFxUSB30DeviceDscr);
    Cy_USBD_SetDscr(&usbdCtxt, CY_USB_SET_HS_DEVICE_DSCR, 0, (uint8_t *)CyFxUSB20DeviceDscr);
    Cy_USBD_SetDscr(&usbdCtxt, CY_USB_SET_SS_BOS_DSCR, 0, (uint8_t *)CyFxUSBBOSDscr);
    Cy_USBD_SetDscr(&usbdCtxt, CY_USB_SET_DEVICE_QUAL_DSCR, 0, (uint8_t *)CyFxUSBDeviceQualDscr);
    Cy_USBD_SetDscr(&usbdCtxt, CY_USB_SET_SS_CONFIG_DSCR, 0, (uint8_t *)CyFxUSBSSConfigDscr);
    Cy_USBD_SetDscr(&usbdCtxt, CY_USB_SET_HS_CONFIG_DSCR, 0, (uint8_t *)CyFxUSBHSConfigDscr);
    Cy_USBD_SetDscr(&usbdCtxt, CY_USB_SET_FS_CONFIG_DSCR, 0, (uint8_t *)CyFxUSBFSConfigDscr);
    Cy_USBD_SetDscr(&usbdCtxt, CY_USB_SET_STRING_DSCR, 0, (uint8_t *)CyFxUSBStringLangIDDscr);
    Cy_USBD_SetDscr(&usbdCtxt, CY_USB_SET_STRING_DSCR, 1, (uint8_t *)CyFxUSBManufactureDscr);
    Cy_USBD_SetDscr(&usbdCtxt, CY_USB_SET_STRING_DSCR, 2, (uint8_t *)CyFxUSBProductDscr);
}


/*****************************************************************************
* Function Name: main(void)
******************************************************************************
* Summary:
*  Entry to the application.
*
* Parameters:
*  void
*
* Return:
*  Does not return.
*****************************************************************************/
int main(void)
{
    /* Initialize clock and interrupts */
    Cy_App_Device_Init();

    /* Initialize application contexts */
    Cy_App_Init_Contexts();    

    /* Initialize debug interface */
    Cy_App_Debug_Init();

    /* Initialize the HbDma IP and DMA Manager */
    Cy_App_HBDma_Init();

    /* Initialize the USBD layer */
    Cy_USB_USBD_Init(&appCtxt, &usbdCtxt, pCpuDmacBase, &hsCalCtxt, &ssCalCtxt, &HBW_MgrCtxt);

    /* Initialize USB Descriptors */
    Cy_App_USB_Descriptor_Init();

    /* Initialize the application and create an application thread to handle runtime events. */
    Cy_USB_AppInit(&appCtxt, &usbdCtxt, pCpuDmacBase, pCpuDw0Base, pCpuDw1Base, &HBW_MgrCtxt);
    
    /* Invokes scheduler: Not expected to return. */
    vTaskStartScheduler();
    while (1);
    return 0;
}

/* [] END OF FILE */
