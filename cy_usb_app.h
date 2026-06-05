/***************************************************************************//**
* \file cy_usb_app.h
* \version 1.0
*
* Header file providing interface definitions for the USB Slave FIFO application.
*
*******************************************************************************
* \copyright
* (c) (2021-2023), Cypress Semiconductor Corporation (an Infineon company) or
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

#ifndef _CY_USB_APP_H_
#define _CY_USB_APP_H_

#include "cy_debug.h"
#include "cy_usbhs_dw_wrapper.h"

#if defined (__cplusplus)
extern "C" {
#endif

#define CY_HBDMA_TOTAL_DSCR_SIZE   (16384)
#define CY_HBDMA_BUF_HEAP_SIZE     (896 * 1024)

#define CY_USB_NUM_ENDP_CONFIGURED (16) /*NUM_ENDP loopback pairs + EP0*/

#define SLFF_MAX_BUFFER_COUNT   1
#define SLFF_MAX_BUFFER_SIZE    (1024)

#define FPGA_DMA_BUFFER_SIZE (SLFF_MAX_BUFFER_SIZE)

#define CY_SLFF_STREAM_EP_BURST (0x1)

/*Related to WINUSB*/
#define MS_VENDOR_CODE        (0xF0)

#define ENABLE_USB_EVENT_LOGS (0)

/* P4.0 is used for VBus detect functionality. */
#define VBUS_DETECT_GPIO_PORT                                       (P4_0_PORT)
#define VBUS_DETECT_GPIO_PIN                                        (P4_0_PIN)
#define VBUS_DETECT_GPIO_INTR                                       (ioss_interrupts_gpio_dpslp_4_IRQn)
#define VBUS_DETECT_STATE                                           (0u)
#define CY_USB_DEVICE_MSG_QUEUE_SIZE        20
#define CY_USB_DEVICE_MSG_SIZE              (sizeof (cy_stc_usbd_app_msg_t))
#define CY_USB_VBUS_CHANGE_INTR             (0x01)   /* VBus change interrupt received. */
#define CY_USB_VBUS_CHANGE_DEBOUNCED        (0x02)   /* VBus change status has been debounced. */

extern uint8_t glOsString[];
extern uint8_t glOsCompatibilityId[];
extern uint8_t glOsFeature[];

typedef struct cy_stc_usb_app_ctxt_ cy_stc_usb_app_ctxt_t;


/* USBD layer return code shared between USBD layer and Application layer. */
typedef enum cy_en_usb_app_ret_code_ {
    CY_USB_APP_STATUS_SUCCESS=0,
    CY_USB_APP_STATUS_FAILURE,
}cy_en_usb_app_ret_code_t;

/*
 * Number of DMA descriptors needed per DMA/DW channel to read/write data is 3.
 * The first one is used to transfer all full packets using 4-byte transfers.
 * The second one is used to transfer the 4-byte multiple part of any short packet at the end of the transfer.
 * The third one is used to transfer the 1 to 3 bytes of remaining data using 1-byte transfers.
 */
#define DSCRS_PER_CHN   (3u)

/* 
 * USB application data structure which is bridge between USB system and device
 * functionality.
 * It maintains some usb system information which comes from USBD and it also
 * maintains info about functionality.
 */
struct cy_stc_usb_app_ctxt_
{
    bool hbChannelCreated;	
    uint8_t firstInitDone;
    uint8_t devAddr;
    cy_en_usb_device_state_t devState;
    cy_en_usb_device_state_t prevDevState;
    cy_en_usb_speed_t devSpeed;
    uint8_t prevAltSetting;
    cy_stc_app_endp_dma_set_t endpInDma[CY_USB_MAX_ENDP_NUMBER];
    cy_stc_app_endp_dma_set_t endpOutDma[CY_USB_MAX_ENDP_NUMBER];
    DMAC_Type *pCpuDmacBase;
    DW_Type *pCpuDw0Base;
    DW_Type *pCpuDw1Base;
    cy_stc_hbdma_mgr_context_t *pHbDmaMgrCtxt;
    cy_stc_usb_usbd_ctxt_t *pUsbdCtxt;
    cy_stc_hbdma_channel_t *hbBulkOutChannel[CY_USB_MAX_ENDP_NUMBER];
    cy_stc_hbdma_channel_t *hbBulkInChannel[CY_USB_MAX_ENDP_NUMBER];
    TaskHandle_t slffTaskHandle;
    uint8_t txPendingToFPGA[CY_USB_MAX_ENDP_NUMBER];
    bool vbusChangeIntr;                        /** VBus change interrupt received flag. */
    bool vbusPresent;                           /** VBus presence indicator flag. */
    bool usbConnectDone;                        /** USB connection status flag. */
    QueueHandle_t AppMsgQueue;                  /** Application message queue handle. */
    TimerHandle_t vbusDebounceTimer;            /** VBus change debounce timer handle. */
};

/*****************************************************************************
 * Function Name: Cy_USB_AppInit
 *****************************************************************************
 * \brief
 *  Initialize USB application data structures, register callbacks, and create tasks
 *
 * Parameters:
 *  \param pAppCtxt
 *  USB application context pointer
 *  \param pUsbdCtxt
 *  USB device context pointer
 *  \param pCpuDmacBase
 *  CPU DMAC base pointer
 *  \param pCpuDw0Base
 *  CPU DW0 base pointer
 *  \param pCpuDw1Base
 *  CPU DW1 base pointer
 *  \param pHbDmaMgrCtxt
 *  High bandwidth DMA manager context pointer
 *
 * Return:
 *  void
 *****************************************************************************/
void Cy_USB_AppInit(cy_stc_usb_app_ctxt_t *pAppCtxt, cy_stc_usb_usbd_ctxt_t *pUsbdCtxt, 
                    DMAC_Type *pCpuDmacBase, DW_Type *pCpuDw0Base, DW_Type *pCpuDw1Base, 
                    cy_stc_hbdma_mgr_context_t *pHbDmaMgrCtxt);

/*****************************************************************************
 * Function Name: Cy_USB_AppRegisterCallback
 *****************************************************************************
 * \brief
 *  Register all USB device callbacks with USBD layer
 *
 * Parameters:
 *  \param pAppCtxt
 *  USB application context pointer
 *
 * Return:
 *  void
 *****************************************************************************/
void Cy_USB_AppRegisterCallback(cy_stc_usb_app_ctxt_t *pAppCtxt);

/*****************************************************************************
 * Function Name: Cy_App_USBSetCfgCallback
 *****************************************************************************
 * \brief
 *  Callback function invoked by USBD when set configuration is received
 *
 * Parameters:
 *  \param pAppCtxt
 *  Application context pointer
 *  \param pUsbdCtxt
 *  USB device context pointer
 *  \param pMsg
 *  USB CAL message pointer
 *
 * Return:
 *  void
 *****************************************************************************/
void Cy_App_USBSetCfgCallback(void *pAppCtxt, cy_stc_usb_usbd_ctxt_t *pUsbdCtxt, cy_stc_usb_cal_msg_t *pMsg);
/*****************************************************************************
 * Function Name: Cy_App_USBBusResetCallback
 *****************************************************************************
 * \brief
 *  Callback function invoked by USBD when bus detects RESET
 *
 * Parameters:
 *  \param pAppCtxt
 *  Application context pointer
 *  \param pUsbdCtxt
 *  USB device context pointer
 *  \param pMsg
 *  USB CAL message pointer
 *
 * Return:
 *  void
 *****************************************************************************/
void Cy_App_USBBusResetCallback(void *pAppCtxt, cy_stc_usb_usbd_ctxt_t *pUsbdCtxt, cy_stc_usb_cal_msg_t *pMsg);
/*****************************************************************************
 * Function Name: Cy_App_USBBusResetDoneCallback
 *****************************************************************************
 * \brief
 *  Callback function invoked by USBD when RESET is completed
 *
 * Parameters:
 *  \param pAppCtxt
 *  Application context pointer
 *  \param pUsbdCtxt
 *  USB device context pointer
 *  \param pMsg
 *  USB CAL message pointer
 *
 * Return:
 *  void
 *****************************************************************************/
void Cy_App_USBBusResetDoneCallback(void *pAppCtxt, cy_stc_usb_usbd_ctxt_t *pUsbdCtxt, cy_stc_usb_cal_msg_t *pMsg);
/*****************************************************************************
 * Function Name: Cy_App_USBBusSpeedCallback
 *****************************************************************************
 * \brief
 *  Callback function invoked by USBD when speed is identified or speed change is detected
 *
 * Parameters:
 *  \param pAppCtxt
 *  Application context pointer
 *  \param pUsbdCtxt
 *  USB device context pointer
 *  \param pMsg
 *  USB CAL message pointer
 *
 * Return:
 *  void
 *****************************************************************************/
void Cy_App_USBBusSpeedCallback(void *pAppCtxt, cy_stc_usb_usbd_ctxt_t *pUsbdCtxt, cy_stc_usb_cal_msg_t *pMsg);
/*****************************************************************************
 * Function Name: Cy_App_USBSetupCallback
 *****************************************************************************
 * \brief
 *  Callback function invoked by USBD when SETUP packet is received
 *
 * Parameters:
 *  \param pAppCtxt
 *  Application context pointer
 *  \param pUsbdCtxt
 *  USB device context pointer
 *  \param pMsg
 *  USB CAL message pointer
 *
 * Return:
 *  void
 *****************************************************************************/
void Cy_App_USBSetupCallback(void *pAppCtxt, cy_stc_usb_usbd_ctxt_t *pUsbdCtxt, cy_stc_usb_cal_msg_t *pMsg);
/*****************************************************************************
 * Function Name: Cy_App_USBSuspendCallback
 *****************************************************************************
 * \brief
 *  Callback function invoked by USBD when Suspend signal/message is detected
 *
 * Parameters:
 *  \param pAppCtxt
 *  Application context pointer
 *  \param pUsbdCtxt
 *  USB device context pointer
 *  \param pMsg
 *  USB CAL message pointer
 *
 * Return:
 *  void
 *****************************************************************************/
void Cy_App_USBSuspendCallback(void *pAppCtxt, cy_stc_usb_usbd_ctxt_t *pUsbdCtxt, cy_stc_usb_cal_msg_t *pMsg);
/*****************************************************************************
 * Function Name: Cy_App_USBResumeCallback
 *****************************************************************************
 * \brief
 *  Callback function invoked by USBD when Resume signal/message is detected
 *
 * Parameters:
 *  \param pAppCtxt
 *  Application context pointer
 *  \param pUsbdCtxt
 *  USB device context pointer
 *  \param pMsg
 *  USB CAL message pointer
 *
 * Return:
 *  void
 *****************************************************************************/
void Cy_App_USBResumeCallback (void *pAppCtxt, cy_stc_usb_usbd_ctxt_t *pUsbdCtxt, cy_stc_usb_cal_msg_t *pMsg);
/*****************************************************************************
 * Function Name: Cy_App_USBSetIntfCallback
 *****************************************************************************
 * \brief
 *  Callback function invoked by USBD when SET_INTERFACE is received
 *
 * Parameters:
 *  \param pAppCtxt
 *  Application context pointer
 *  \param pUsbdCtxt
 *  USB device context pointer
 *  \param pMsg
 *  USB CAL message pointer
 *
 * Return:
 *  void
 *****************************************************************************/
void Cy_App_USBSetIntfCallback(void *pAppCtxt, cy_stc_usb_usbd_ctxt_t *pUsbdCtxt, cy_stc_usb_cal_msg_t *pMsg);
/*****************************************************************************
 * Function Name: Cy_App_USBSlpCallback
 *****************************************************************************
 * \brief
 *  Function called by USBD layer when SLP message comes
 *
 * Parameters:
 *  \param pUsbApp
 *  Application context pointer
 *  \param pUsbdCtxt
 *  USB device context pointer
 *  \param pMsg
 *  USB CAL message pointer
 *
 * Return:
 *  void
 *****************************************************************************/
void Cy_App_USBSlpCallback(void *pUsbApp, cy_stc_usb_usbd_ctxt_t *pUsbdCtxt, cy_stc_usb_cal_msg_t *pMsg);
/*****************************************************************************
 * Function Name: Cy_USB_AppInitDmaIntr
 *****************************************************************************
 * \brief
 *  Initialize DMA interrupt for USB endpoints
 *
 * Parameters:
 *  \param endpNumber
 *  Endpoint number
 *  \param endpDirection
 *  Endpoint direction (IN/OUT)
 *  \param userIsr
 *  User ISR function pointer
 *
 * Return:
 *  void
 *****************************************************************************/
void Cy_USB_AppInitDmaIntr(uint32_t endpNumber, cy_en_usb_endp_dir_t endpDirection, cy_israddress userIsr);
/*****************************************************************************
 * Function Name: Cy_USB_AppClearDmaInterrupt
 *****************************************************************************
 * \brief
 *  Clear DMA interrupt for USB endpoints
 *
 * Parameters:
 *  \param pAppCtxt
 *  Application context pointer
 *  \param endpNumber
 *  Endpoint number
 *  \param endpDirection
 *  Endpoint direction (IN/OUT)
 *
 * Return:
 *  void
 *****************************************************************************/
void Cy_USB_AppClearDmaInterrupt(cy_stc_usb_app_ctxt_t *pAppCtxt, uint32_t endpNumber, cy_en_usb_endp_dir_t endpDirection);


/*****************************************************************************
 * Function Name: Cy_App_InitLvdsInterface
 *****************************************************************************
 * \brief
 *  Initialize LVDS interface
 *
 * Parameters:
 *  None
 *
 * Return:
 *  void
 *****************************************************************************/
void Cy_App_InitLvdsInterface(void);

#if defined (__cplusplus)
}
#endif

#endif /* _CY_USB_APP_H_ */
