/***************************************************************************//**
* \file cy_usb_app.c
* \version 1.0
*
* Implements the USB data handling part of the Slave FIFO application.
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
#include "cy_app_utils.h"
#include "queue.h"
#include "task.h"
#include "cy_pdl.h"
#include "cy_device.h"
#include "cy_usbhs_dw_wrapper.h"
#include "cy_usb_common.h"
#include "cy_hbdma.h"
#include "cy_hbdma_mgr.h"
#include "cy_usb_usbd.h"
#include "cy_usb_app.h"
#include "cy_debug.h"
#include "cy_fpga.h"
#include "cy_app_i2c.h"

static uint32_t __attribute__((section(".descSection"), used)) __attribute__((aligned(32))) Ep0TestBuffer[32U];
__attribute__((section(".descSection"), used)) uint32_t SetSelDataBuffer[8] __attribute__((aligned(32)));

/* Whether SET_CONFIG is complete or not. */
static volatile bool cy_slff_devconfigured = false;

bool Cy_App_EnableUSBConnection(cy_stc_usb_app_ctxt_t *pAppCtxt);

extern cy_israddress GetEPInDmaIsr(uint8_t epNum);
extern cy_israddress GetEPOutDmaIsr(uint8_t epNum);

/*****************************************************************************
 * Function Name: Cy_App_HandleRxEvent
 *****************************************************************************
 * \brief
 *  Handle RX data transfer event for USB endpoints
 *
 * Parameters:
 *  \param pUsbApp
 *  USB application context pointer
 *  \param pChHandle
 *  DMA channel handle pointer
 *  \param incFlag
 *  Increment flag for buffer counting
 *
 * Return:
 *  void
 *****************************************************************************/
static void Cy_App_HandleRxEvent (cy_stc_usb_app_ctxt_t  *pUsbApp, cy_stc_hbdma_channel_t *pChHandle, bool incFlag)
{
    cy_en_hbdma_mgr_status_t   status;
    cy_stc_hbdma_buff_status_t buffStat;

    /* Wait for a free buffer. */
    status = Cy_HBDma_Channel_GetBuffer(pChHandle, &buffStat);
    if (status != CY_HBDMA_MGR_SUCCESS)
    {
        DBG_APP_ERR("RX:GetBuffer Error:0x%x\r\n", status);
        return;
    }
    
    /* Commit the buffer for transfer */
    status = Cy_HBDma_Channel_CommitBuffer(pChHandle, &buffStat);
    if (status != CY_HBDMA_MGR_SUCCESS)
    {
        DBG_APP_ERR("RX:HB-DMA CommitBuffer Error:0x%x\r\n", status);
    }
}

/*****************************************************************************
 * Function Name: Cy_App_HandleTxEvent
 *****************************************************************************
 * \brief
 *  Handle TX data transfer event for USB endpoints
 *
 * Parameters:
 *  \param pUsbApp
 *  USB application context pointer
 *  \param pChHandle
 *  DMA channel handle pointer
 *
 * Return:
 *  void
 *****************************************************************************/
static void Cy_App_HandleTxEvent (cy_stc_usb_app_ctxt_t  *pUsbApp, cy_stc_hbdma_channel_t *pChHandle)
{
    cy_en_hbdma_mgr_status_t   status;
    cy_stc_hbdma_buff_status_t buffStat;

        /* Wait for a free buffer. */
        status = Cy_HBDma_Channel_GetBuffer(pChHandle, &buffStat);
        if (status != CY_HBDMA_MGR_SUCCESS)
        {
            DBG_APP_ERR("TX:GetBuffer Error:0x%x\r\n", status);
            return;
        }

        status = Cy_HBDma_Channel_CommitBuffer(pChHandle, &buffStat);
        if (status != CY_HBDMA_MGR_SUCCESS)
        {
            DBG_APP_ERR("TX:HB-DMA CommitBuffer Error:0x%x\r\n", status);
        }
}

/*****************************************************************************
 * Function Name: Cy_App_HbDmaRxCallback
 *****************************************************************************
 * \brief
 *  DMA callback function for channels receiving data into LVDS socket
 *
 * Parameters:
 *  \param handle
 *  DMA channel handle
 *  \param type
 *  DMA callback type
 *  \param pbufStat
 *  Buffer status pointer
 *  \param userCtx
 *  User context pointer
 *
 * Return:
 *  void
 *****************************************************************************/
void Cy_App_HbDmaRxCallback(
        cy_stc_hbdma_channel_t *handle,
        cy_en_hbdma_cb_type_t type,
        cy_stc_hbdma_buff_status_t *pbufStat,
        void *userCtx)
{
    cy_stc_usb_app_ctxt_t *pAppCtxt = (cy_stc_usb_app_ctxt_t *)userCtx;

    if (type == CY_HBDMA_CB_PROD_EVENT)
    {
        DBG_APP_TRACE("Prod:FPGA->LVDS(EP:0x%x)\r\n",handle->endpAddr);
        Cy_App_HandleRxEvent(pAppCtxt, handle, 1);
    }
}

/*****************************************************************************
 * Function Name: Cy_App_HbDmaTxCallback
 *****************************************************************************
 * \brief
 *  DMA callback function for channels transmitting data out of LVDS socket
 *
 * Parameters:
 *  \param handle
 *  DMA channel handle
 *  \param type
 *  DMA callback type
 *  \param pbufStat
 *  Buffer status pointer
 *  \param userCtx
 *  User context pointer
 *
 * Return:
 *  void
 *****************************************************************************/
void Cy_App_HbDmaTxCallback(
        cy_stc_hbdma_channel_t *handle,
        cy_en_hbdma_cb_type_t type,
        cy_stc_hbdma_buff_status_t *pbufStat,
        void *userCtx)
{
    cy_stc_usb_app_ctxt_t *pAppCtxt = (cy_stc_usb_app_ctxt_t *)userCtx;
    uint8_t endpNum = handle->endpAddr;
    uint8_t pendingTransfers = pAppCtxt->txPendingToFPGA[endpNum];

    if (type == CY_HBDMA_CB_PROD_EVENT)
    {
        /*
         * Received data from USB OUT EP. Signal to the FPGA to start
         * the read from this FX device/socket.
         */
        DBG_APP_TRACE("Prod:USB->LVCMOS(EP:0x%x)\r\n",handle->endpAddr);
        Cy_App_HandleTxEvent(pAppCtxt, handle);
        
        /*Signal to FPGA that the device is ready for data transfer*/
        Cy_App_SetDeviceStreamCtrl(pAppCtxt, GET_TX_DEVICE_NUM_FROM_EP(endpNum), true);

        pAppCtxt->txPendingToFPGA[handle->endpAddr]++;
    }
    else if (type == CY_HBDMA_CB_CONS_EVENT)
    {
        pendingTransfers--;
        if(pendingTransfers == 0)
        {
            pAppCtxt->txPendingToFPGA[endpNum] = 0;
            /*FPGA has already consumed the data, signal that the device is no longer ready for data transfer*/
            Cy_App_SetDeviceStreamCtrl(pAppCtxt, GET_TX_DEVICE_NUM_FROM_EP(endpNum), false);
        }
        DBG_APP_TRACE("Cons:LVDS->FPGA(EP:0x%x)\r\n",handle->endpAddr);
    }
}
/*****************************************************************************
 * Function Name: Cy_App_SendMsgToTask
 *****************************************************************************
 * \brief
 *  Function that sends a message to the USB application task
 *
 * Parameters:
 *  \param pAppCtxt
 *  Application layer context pointer
 *  \param pMsg
 *  Message pointer to be sent to the task
 *
 * Return:
 *  void
 *****************************************************************************/
static void Cy_App_SendMsgToTask (
        cy_stc_usb_app_ctxt_t *pAppCtxt,
        cy_stc_usbd_app_msg_t *pMsg)
{
    BaseType_t status;
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;

    if ((pAppCtxt != NULL) && (pMsg != NULL)) {
        /* Send the message to the task. */
        status = xQueueSendFromISR(pAppCtxt->AppMsgQueue, pMsg, &xHigherPriorityTaskWoken);
        (void)status;
        (void)xHigherPriorityTaskWoken;
    }
}
/*****************************************************************************
 * Function Name: Cy_App_VbusDebounceTimerCallback
 *****************************************************************************
 * \brief
 *  Timer used to do debounce on VBus changed interrupt notification
 *
 * Parameters:
 *  \param xTimer
 *  Timer Handle
 *
 * Return:
 *  void
 *****************************************************************************/
void
Cy_App_VbusDebounceTimerCallback (TimerHandle_t xTimer)
{
    cy_stc_usb_app_ctxt_t *pAppCtxt = (cy_stc_usb_app_ctxt_t *)pvTimerGetTimerID(xTimer);
    cy_stc_usbd_app_msg_t xMsg;

    if (pAppCtxt->vbusChangeIntr) {
        /* Notify the VCOM task that VBus debounce is complete. */
        xMsg.type = CY_USB_VBUS_CHANGE_DEBOUNCED;
        Cy_App_SendMsgToTask(pAppCtxt, &xMsg);

        /* Clear and re-enable the interrupt. */
        pAppCtxt->vbusChangeIntr = false;
        Cy_GPIO_ClearInterrupt(VBUS_DETECT_GPIO_PORT, VBUS_DETECT_GPIO_PIN);
        Cy_GPIO_SetInterruptMask(VBUS_DETECT_GPIO_PORT, VBUS_DETECT_GPIO_PIN, 1);
    }
}   /* end of function  */

/*****************************************************************************
 * Function Name: Cy_App_TaskHandler
 *****************************************************************************
 * \brief
 *  Main USB application task handler
 *
 * Parameters:
 *  \param pTaskParam
 *  Task parameter containing application context
 *
 * Return:
 *  void
 *****************************************************************************/
void Cy_App_TaskHandler(void *pTaskParam)
{
    cy_stc_usb_app_ctxt_t *pAppCtxt = (cy_stc_usb_app_ctxt_t *)pTaskParam;
    cy_stc_usbd_app_msg_t queueMsg;
    BaseType_t xStatus;
#if ENABLE_FPGA_CONFIG
    bool isFpgaConfigured = false;
    Cy_FPGA_InitConfigInterface(pAppCtxt,PASSIVE_SERIAL_x4_MODE);
    isFpgaConfigured = Cy_FPGA_StartConfiguration(pAppCtxt, PASSIVE_SERIAL_x4_MODE);
    ASSERT_NON_BLOCK(true == isFpgaConfigured, isFpgaConfigured);
#else
    /* FX initializes the required pins and waits for FPGA configuration to complete */
    Cy_FPGA_WaitForConfiguration(pAppCtxt);
#endif /*ENABLE_FPGA_CONFIG*/

    /*Configure I2C slave in FPGA for operation*/
    Cy_USB_I2CInit();
    Cy_FPGAGetVersion(pAppCtxt);
    Cy_App_ConfigFpgaRegisters(pAppCtxt);
    Cy_App_InitLvdsInterface();
    
    /* If VBus is present, enable the USB connection. */
    pAppCtxt->vbusPresent = (Cy_GPIO_Read(VBUS_DETECT_GPIO_PORT, VBUS_DETECT_GPIO_PIN) == VBUS_DETECT_STATE);
    if (pAppCtxt->vbusPresent) 
    {
        Cy_App_EnableUSBConnection(pAppCtxt);
    }
    else 
    {
        DBG_APP_ERR("VBUS not present. Not trying for connection now\r\n");
    }

    for (;;)
    {
#if ENABLE_USB_EVENT_LOGS
        /* Print out any pending USB event log data. */
        Cy_App_PrintUSBEventLogs(pAppCtxt->pUsbdCtxt);
#endif
        /*
         * Wait until some data is received from the queue.
         * Timeout after 20 ms.
         */

        xStatus = xQueueReceive(pAppCtxt->AppMsgQueue, &queueMsg,20);
        if (xStatus != pdPASS) {
            continue;
        }

        switch (queueMsg.type) {
            case CY_USB_VBUS_CHANGE_INTR:
                /* Start the debounce timer. */
                xTimerStart(pAppCtxt->vbusDebounceTimer, 0);
                break;

            case CY_USB_VBUS_CHANGE_DEBOUNCED:
                /* Check whether VBus state has changed. */
                pAppCtxt->vbusPresent = (Cy_GPIO_Read(VBUS_DETECT_GPIO_PORT, VBUS_DETECT_GPIO_PIN) == VBUS_DETECT_STATE);
                if (pAppCtxt->vbusPresent) {
                    if (!pAppCtxt->usbConnectDone) {
                        DBG_APP_INFO("Enabling USB connection due to VBus detect\r\n");
                        Cy_App_EnableUSBConnection(pAppCtxt);
                    }
                } else {
                    if (pAppCtxt->usbConnectDone) {
                        Cy_App_EnableUSBConnection(pAppCtxt);
                        DBG_APP_INFO("Disabling USB connection due to VBus removal\r\n");
                        Cy_App_EnableUSBConnection(pAppCtxt);
                    }
                }  
                break;
        }
    } /* End of for(;;) */
}

/*****************************************************************************
 * Function Name: Cy_App_EnableUSBConnection
 *****************************************************************************
 * \brief
 *  Enable or disable USB device connection
 *
 * Parameters:
 *  \param pAppCtxt
 *  USB application context pointer
 *
 * Return:
 *  bool - Connection status
 *****************************************************************************/
bool Cy_App_EnableUSBConnection(cy_stc_usb_app_ctxt_t *pAppCtxt)
{
    Cy_USBD_ConnectDevice(pAppCtxt->pUsbdCtxt, USB_CONN_TYPE);
    DBG_APP_INFO("ConnectDone\r\n");
    return true;
}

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
                    cy_stc_hbdma_mgr_context_t *pHbDmaMgrCtxt)
{
    uint32_t index;
    BaseType_t status = pdFALSE;
    cy_stc_app_endp_dma_set_t *pEndpInDma;
    cy_stc_app_endp_dma_set_t *pEndpOutDma;

    pAppCtxt->devState = CY_USB_DEVICE_STATE_DISABLE;
    pAppCtxt->prevDevState = CY_USB_DEVICE_STATE_DISABLE;
    pAppCtxt->devSpeed = CY_USBD_USB_DEV_FS;
    pAppCtxt->devAddr = 0x00;
    pAppCtxt->prevAltSetting = 0x00;
    pAppCtxt->pHbDmaMgrCtxt = pHbDmaMgrCtxt;
    pAppCtxt->pCpuDmacBase = pCpuDmacBase;
    pAppCtxt->pCpuDw0Base = pCpuDw0Base;
    pAppCtxt->pCpuDw1Base = pCpuDw1Base;
    pAppCtxt->pUsbdCtxt = pUsbdCtxt;
    pAppCtxt->hbChannelCreated = false;

    for (index = 0x01; index < CY_USB_MAX_ENDP_NUMBER; index++)
    {
        pEndpInDma = &(pAppCtxt->endpInDma[index]);
        memset((void *)pEndpInDma, 0, sizeof(cy_stc_app_endp_dma_set_t));
        pEndpInDma->channel = index;

        pEndpOutDma = &(pAppCtxt->endpOutDma[index]);
        memset((void *)pEndpOutDma, 0, sizeof(cy_stc_app_endp_dma_set_t));
        pEndpOutDma->channel = index;
    }

    /*
     * Callbacks registered with USBD layer. These callbacks will be called
     * based on appropriate event.
     */
    Cy_USB_AppRegisterCallback(pAppCtxt);

    if (!(pAppCtxt->firstInitDone))
    {
        pAppCtxt->vbusChangeIntr = false;
        pAppCtxt->vbusPresent = false;
        pAppCtxt->usbConnectDone = false;

        /* create queue and register it to kernel. */
        pAppCtxt->AppMsgQueue = xQueueCreate(CY_USB_DEVICE_MSG_QUEUE_SIZE,
                                        CY_USB_DEVICE_MSG_SIZE);

        if (pAppCtxt->AppMsgQueue == NULL){
            DBG_APP_ERR("QueuecreateFail\r\n");
            return;
        }
        vQueueAddToRegistry(pAppCtxt->AppMsgQueue, "AppMsgQueue");        
        /* Create task and check status to confirm task created properly. */
        status = xTaskCreate(Cy_App_TaskHandler, "SlaveFIFODeviceTask", 2048,
                             (void *)pAppCtxt, 5, &(pAppCtxt->slffTaskHandle));

        if (status != pdPASS)
        {
            DBG_APP_ERR("TaskcreateFail\r\n");
            return;
        }

        pAppCtxt->vbusDebounceTimer = xTimerCreate("VbusDebounceTimer", 200, pdFALSE,
                (void *)pAppCtxt, Cy_App_VbusDebounceTimerCallback);

        if (pAppCtxt->vbusDebounceTimer == NULL)
        {
            DBG_APP_ERR("Debounce Timer create failed\r\n");
            return;
        }

        pAppCtxt->firstInitDone = 0x01;
    }

    /* Zero out the EP0 test buffer. */
    memset((uint8_t *)Ep0TestBuffer, 0, sizeof(Ep0TestBuffer));
}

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
void Cy_USB_AppRegisterCallback(cy_stc_usb_app_ctxt_t *pAppCtxt)
{
    cy_stc_usb_usbd_ctxt_t *pUsbdCtxt = pAppCtxt->pUsbdCtxt;
    Cy_USBD_RegisterCallback(pUsbdCtxt, CY_USB_USBD_CB_RESET, Cy_App_USBBusResetCallback);
    Cy_USBD_RegisterCallback(pUsbdCtxt, CY_USB_USBD_CB_RESET_DONE, Cy_App_USBBusResetDoneCallback);
    Cy_USBD_RegisterCallback(pUsbdCtxt, CY_USB_USBD_CB_BUS_SPEED, Cy_App_USBBusSpeedCallback);
    Cy_USBD_RegisterCallback(pUsbdCtxt, CY_USB_USBD_CB_SETUP, Cy_App_USBSetupCallback);
    Cy_USBD_RegisterCallback(pUsbdCtxt, CY_USB_USBD_CB_SUSPEND, Cy_App_USBSuspendCallback);
    Cy_USBD_RegisterCallback(pUsbdCtxt, CY_USB_USBD_CB_RESUME, Cy_App_USBResumeCallback);
    Cy_USBD_RegisterCallback(pUsbdCtxt, CY_USB_USBD_CB_SET_CONFIG, Cy_App_USBSetCfgCallback);
    Cy_USBD_RegisterCallback(pUsbdCtxt, CY_USB_USBD_CB_SET_INTF, Cy_App_USBSetIntfCallback);
    Cy_USBD_RegisterCallback(pUsbdCtxt, CY_USB_USBD_CB_SLP, Cy_App_USBSlpCallback);
}

/* Configure and enable HBW DMA channels */
/*****************************************************************************
 * Function Name: Cy_App_SetupEndpDmaParamsSs
 *****************************************************************************
 * \brief
 *  Configure and enable DMA channels for USB endpoints
 *
 * Parameters:
 *  \param pUsbApp
 *  USB application context pointer
 *  \param pEndpDscr
 *  Endpoint descriptor pointer
 *
 * Return:
 *  void
 *****************************************************************************/
static void Cy_App_SetupEndpDmaParamsSs(cy_stc_usb_app_ctxt_t *pUsbApp, uint8_t *pEndpDscr)
{
    cy_stc_hbdma_chn_config_t dmaConfig;
    cy_en_hbdma_mgr_status_t mgrStat;
    cy_stc_app_endp_dma_set_t *pEndpDmaSet;
    uint8_t *pCompDscr;
    uint8_t  burstSize;
    uint16_t maxPktSize;
    uint32_t endpNum, endpDir;
    uint32_t dmaBufferSize = SLFF_MAX_BUFFER_SIZE;

    DBG_APP_TRACE("AppSetupEndpDmaParamsSs >> \r\n");

    Cy_USBD_GetEndpNumMaxPktDir(pEndpDscr, &endpNum, &maxPktSize, &endpDir);
	/*Set DMA buffer to 512 bytes for USB 2.0 to match FX Control Center’s 512-byte loopback operation.*/
	if(pUsbApp->devSpeed <= CY_USBD_USB_DEV_HS)
	{
		dmaBufferSize = maxPktSize;
	}

    pCompDscr = Cy_USBD_GetSsEndpCompDscr(pUsbApp->pUsbdCtxt, pEndpDscr);
    Cy_USBD_GetEndpCompnMaxburst(pCompDscr, &burstSize);

    DBG_APP_INFO("EndpDmaParamsSS endpNum:0x%x maxPktSize:0x%x burstSize:0x%x endpDir:0x%x \r\n",
                  endpNum, maxPktSize, burstSize,endpDir);

    if(endpDir) /* RX: Data Received from Port 0*/
    {
        pEndpDmaSet = &(pUsbApp->endpInDma[endpNum]);
        pEndpDmaSet->maxPktSize = maxPktSize;
        pEndpDmaSet->valid      = 0x01;
        pEndpDmaSet->channel    = endpNum;

        dmaConfig.size          = dmaBufferSize;      /* DMA Buffer Size in bytes */
        dmaConfig.count         = SLFF_MAX_BUFFER_COUNT;     /* DMA Buffer Count */
        dmaConfig.bufferMode    = true;                         /* DMA buffer mode disabled */
        dmaConfig.prodHdrSize   = 0;
        dmaConfig.prodBufSize   = dmaBufferSize;
        dmaConfig.eventEnable   = 0;                            /* Enable for DMA AUTO */
        dmaConfig.intrEnable    = LVDSSS_LVDS_ADAPTER_DMA_SCK_INTR_PRODUCE_EVENT_Msk |
                                  LVDSSS_LVDS_ADAPTER_DMA_SCK_INTR_CONSUME_EVENT_Msk;
        dmaConfig.prodSckCount  = 1;                            /* No. of producer sockets */
        dmaConfig.consSckCount  = 1;                            /* No. of consumer Sockets */
        dmaConfig.prodSck[1]    = (cy_hbdma_socket_id_t)0;      /* Producer Socket ID: None */
        dmaConfig.consSck[1]    = (cy_hbdma_socket_id_t)0;      /* Consumer Socket ID: None */
        dmaConfig.cb            = Cy_App_HbDmaRxCallback;       /* HB-DMA callback */
        dmaConfig.userCtx       = (void *)(pUsbApp);            /* Pass the application context as user context. */
        dmaConfig.chType        = CY_HBDMA_TYPE_IP_TO_IP;       /* DMA Channel type: from LVDS to USB EG. */

        dmaConfig.prodSck[0]    = (cy_hbdma_socket_id_t)(CY_HBDMA_LVDS_SOCKET_00  + (endpNum-1));
        dmaConfig.consSck[0]    = (cy_hbdma_socket_id_t)(CY_HBDMA_USBEG_SOCKET_00 + endpNum);
        dmaConfig.endpAddr      = endpNum;
        if (pUsbApp->devSpeed <= CY_USBD_USB_DEV_HS)
        {
            dmaConfig.chType        = CY_HBDMA_TYPE_IP_TO_IP;
            dmaConfig.consSck[0]    = (cy_hbdma_socket_id_t)(CY_HBDMA_USBHS_IN_EP_00 + endpNum);
            dmaConfig.usbMaxPktSize = maxPktSize;
            dmaConfig.eventEnable   = 0;      /* Event signalling cannot be used with USBHS endpoint. */
            dmaConfig.intrEnable    = LVDSSS_LVDS_ADAPTER_DMA_SCK_INTR_PRODUCE_EVENT_Msk |
                                      LVDSSS_LVDS_ADAPTER_DMA_SCK_INTR_CONSUME_EVENT_Msk;  
        }

		mgrStat = Cy_HBDma_Channel_Create(
			pUsbApp->pUsbdCtxt->pHBDmaMgr,
			&(pUsbApp->endpInDma[endpNum].hbDmaChannel), &dmaConfig);

		if (mgrStat != CY_HBDMA_MGR_SUCCESS) {
			DBG_APP_ERR(
				"DMA RX: ENDP: 0x%x BulkIn channel create failed 0x%x\r\n",
				endpNum, mgrStat);
			return;
		} else {
			/* Store the DMA channel pointer. */
			*(&(pUsbApp->hbBulkInChannel[endpNum])) =
				&(pUsbApp->endpInDma[endpNum].hbDmaChannel);
			mgrStat =
				Cy_HBDma_Channel_Enable((pUsbApp->hbBulkInChannel[endpNum]), 0);
			if (mgrStat != CY_HBDMA_MGR_SUCCESS) {
				DBG_APP_ERR(
					"DMA RX: ENDP: 0x%x BulkIn channel enable failed 0x%x\r\n",
					endpNum, mgrStat);
			} else {
				DBG_APP_INFO(
					"DMA RX: LVDS Socket 0x%x ---> USB Socket 0x%x\r\n",
					endpNum - 1, endpNum);
			}
		}
	}
    else {
        /* DMA Channel config for USB -> LVCMOS path (OUT EP) */
        pEndpDmaSet = &(pUsbApp->endpOutDma[endpNum]);
        pEndpDmaSet->maxPktSize = maxPktSize;
        pEndpDmaSet->valid      = 0x01;
        pEndpDmaSet->channel    = endpNum;

        dmaConfig.size          = dmaBufferSize;    /* DMA Buffer Size in bytes */
        dmaConfig.count         = SLFF_MAX_BUFFER_COUNT;     /* DMA Buffer Count */
        dmaConfig.bufferMode    = true;                         /* DMA buffer mode disabled */
        dmaConfig.prodHdrSize   = 0;
        dmaConfig.prodBufSize   = dmaBufferSize;
        dmaConfig.eventEnable   = 0;                            /* Enable for DMA AUTO */
        dmaConfig.intrEnable    = LVDSSS_LVDS_ADAPTER_DMA_SCK_INTR_PRODUCE_EVENT_Msk |
                                  LVDSSS_LVDS_ADAPTER_DMA_SCK_INTR_CONSUME_EVENT_Msk;
        dmaConfig.prodSckCount  = 1;                            /* No. of producer sockets */
        dmaConfig.consSckCount  = 1;                            /* No. of consumer Sockets */
        dmaConfig.prodSck[1]    = (cy_hbdma_socket_id_t)0;      /* Producer Socket ID: None */
        dmaConfig.consSck[1]    = (cy_hbdma_socket_id_t)0;      /* Consumer Socket ID: None */
        dmaConfig.cb            = Cy_App_HbDmaTxCallback;   /* HB-DMA callback */
        dmaConfig.userCtx       = (void *)(pUsbApp);            /* Pass the application context as user context */
        dmaConfig.chType        = CY_HBDMA_TYPE_IP_TO_IP;       /* DMA Channel type: from USB to LVDS */
        dmaConfig.prodSck[0]    = (cy_hbdma_socket_id_t)(CY_HBDMA_USBIN_SOCKET_00 + endpNum);
        dmaConfig.consSck[0]    = (cy_hbdma_socket_id_t)(CY_HBDMA_LVDS_SOCKET_16 + (endpNum-1));
        dmaConfig.endpAddr      = endpNum;

        if (pUsbApp->devSpeed <= CY_USBD_USB_DEV_HS)
        {
            dmaConfig.chType        = CY_HBDMA_TYPE_IP_TO_IP;
            dmaConfig.prodSck[0]    = (cy_hbdma_socket_id_t)(CY_HBDMA_USBHS_OUT_EP_00 + endpNum);
            dmaConfig.usbMaxPktSize = maxPktSize;
            dmaConfig.eventEnable   = 0;      /* Event signalling cannot be used with USBHS endpoint. */
            dmaConfig.intrEnable    = LVDSSS_LVDS_ADAPTER_DMA_SCK_INTR_PRODUCE_EVENT_Msk |
                                      LVDSSS_LVDS_ADAPTER_DMA_SCK_INTR_CONSUME_EVENT_Msk;  
        }

		mgrStat = Cy_HBDma_Channel_Create(
			pUsbApp->pUsbdCtxt->pHBDmaMgr,
			&pUsbApp->endpOutDma[endpNum].hbDmaChannel, &dmaConfig);
		if (mgrStat != CY_HBDMA_MGR_SUCCESS) {
			DBG_APP_ERR(
				"DMA TX: ENDP:0x%x BulkOut channel create failed 0x%x\r\n",
				endpNum, mgrStat);
			return;
		} else {
			/* Store the DMA channel pointer. */
			*(&(pUsbApp->hbBulkOutChannel[endpNum])) =
				&(pUsbApp->endpOutDma[endpNum].hbDmaChannel);
			mgrStat = Cy_HBDma_Channel_Enable(
				(pUsbApp->hbBulkOutChannel[endpNum]), 0);
			if (mgrStat != CY_HBDMA_MGR_SUCCESS) {
				DBG_APP_ERR("DMA TX: ENDP:0x%x BulkOut channel enable failed "
							"0x%x\r\n\r\n",
							endpNum, mgrStat);
			} else {
				DBG_APP_INFO(
					"DMA TX: USB Socket 0x%x ---> LVDS Socket 0x%x\r\n\r\n",
					endpNum, endpNum - 1);
			}
		}
	}
    /* Set flag to indicate DMA channels have been created. */
    pUsbApp->hbChannelCreated = true;

    return;
} /* end of function  */



/*****************************************************************************
 * Function Name: Cy_USB_AppSetupEndpDmaParams
 *****************************************************************************
 * \brief
 *  Setup DMA related parameters
 *
 * Parameters:
 *  \param pUsbApp
 *  USB application context pointer
 *  \param pEndpDscr
 *  Endpoint descriptor pointer
 *
 * Return:
 *  void
 *****************************************************************************/
void Cy_USB_AppSetupEndpDmaParams(cy_stc_usb_app_ctxt_t *pUsbApp,
                                  uint8_t *pEndpDscr)
{
    Cy_App_SetupEndpDmaParamsSs(pUsbApp, pEndpDscr);
}

/*****************************************************************************
 * Function Name: Cy_USB_AppConfigureEndp
 *****************************************************************************
 * \brief
 *  Configure all endpoints used by application (except EP0)
 *
 * Parameters:
 *  \param pUsbdCtxt
 *  USB device context pointer
 *  \param pEndpDscr
 *  Endpoint descriptor pointer
 *
 * Return:
 *  void
 *****************************************************************************/
void Cy_USB_AppConfigureEndp(cy_stc_usb_usbd_ctxt_t *pUsbdCtxt, uint8_t *pEndpDscr)
{
    cy_stc_usb_endp_config_t endpConfig;
    cy_en_usb_endp_dir_t endpDirection;
    bool valid;
    uint32_t endpType;
    uint32_t endpNumber, dir;
    uint16_t maxPktSize;
    uint32_t isoPkts = 0x00;
    uint8_t burstSize = 0x00;
    uint8_t maxStream = 0x00;
    uint8_t *pCompDscr = NULL;
    cy_en_usbd_ret_code_t usbdRetCode;

    /* If it is not endpoint descriptor then return */
    if (!Cy_USBD_EndpDscrValid(pEndpDscr))
    {
        return;
    }
    Cy_USBD_GetEndpNumMaxPktDir(pEndpDscr, &endpNumber, &maxPktSize, &dir);

    if (dir)
    {
        endpDirection = CY_USB_ENDP_DIR_IN;
    }
    else
    {
        endpDirection = CY_USB_ENDP_DIR_OUT;
    }
    Cy_USBD_GetEndpType(pEndpDscr, &endpType);

    if ((CY_USB_ENDP_TYPE_ISO == endpType) || (CY_USB_ENDP_TYPE_INTR == endpType))
    {
        /* The ISOINPKS setting in the USBHS register is the actual packets per microframe value. */
        isoPkts = ((*((uint8_t *)(pEndpDscr + CY_USB_ENDP_DSCR_OFFSET_MAX_PKT + 1)) & CY_USB_ENDP_ADDL_XN_MASK) >> CY_USB_ENDP_ADDL_XN_POS) + 1;
    }

    valid = 0x01;
    if (pUsbdCtxt->devSpeed > CY_USBD_USB_DEV_HS)
    {
        /* Get companion descriptor and from there get burstSize. */
        pCompDscr = Cy_USBD_GetSsEndpCompDscr(pUsbdCtxt, pEndpDscr);
        Cy_USBD_GetEndpCompnMaxburst(pCompDscr, &burstSize);
        Cy_USBD_GetEndpCompnMaxStream(pCompDscr, &maxStream);
    }

    /* Prepare endpointConfig parameter. */
    endpConfig.endpType = (cy_en_usb_endp_type_t)endpType;
    endpConfig.endpDirection = endpDirection;
    endpConfig.valid = valid;
    endpConfig.endpNumber = endpNumber;
    endpConfig.maxPktSize = (uint32_t)maxPktSize;
    endpConfig.isoPkts = isoPkts;
    endpConfig.burstSize = burstSize;
    endpConfig.streamID = maxStream;
    endpConfig.interval = 0;
    /*
     * allowNakTillDmaRdy = true means device will send NAK
     * till DMA setup is ready. This field is applicable to only
     * ingress direction ie OUT transfer/OUT endpoint.
     * For Egress ie IN transfer, this field is ignored.
     */
    endpConfig.allowNakTillDmaRdy = TRUE;
    usbdRetCode = Cy_USB_USBD_EndpConfig(pUsbdCtxt, endpConfig);

    if(usbdRetCode != CY_USBD_STATUS_SUCCESS)
    {
        DBG_APP_ERR("Endpoint:0x%x config failed. Status:0x%x\r\n", endpNumber, usbdRetCode);
    } else {
        /* Print status of the endpoint configuration to help debug. */
        DBG_APP_INFO("Endpoint:0x%x configured\r\n", endpNumber);
    }
    return;
} /* end of function */


/*****************************************************************************
 * Function Name: Cy_App_EnableHsEpIntr
 *****************************************************************************
 * \brief
 *  Registers Interrupt Service Routines for the DMA (DW) DMA channels 
 *  associated with the OUT and IN endpoints
 *
 * Parameters:
 *  \param pAppCtxt
 *  Pointer to application context structure
 *
 * Return:
 *  void
 *****************************************************************************/
static void Cy_App_EnableHsEpIntr(cy_stc_usb_app_ctxt_t *pAppCtxt)
{
    for(uint8_t ep = 1; ep < CY_USB_MAX_ENDP_NUMBER; ep++)
    {
        Cy_USB_AppInitDmaIntr( ep, CY_USB_ENDP_DIR_OUT, GetEPOutDmaIsr(ep));
        Cy_USB_AppInitDmaIntr( ep, CY_USB_ENDP_DIR_IN, GetEPInDmaIsr(ep));
    }
}



/*****************************************************************************
 * Function Name: Cy_App_USBSetCfgCallback
 *****************************************************************************
 * \brief
 *  Callback function invoked by USBD when USB Set Configuration Request is received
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
void Cy_App_USBSetCfgCallback(void *pAppCtxt, cy_stc_usb_usbd_ctxt_t *pUsbdCtxt,
                              cy_stc_usb_cal_msg_t *pMsg)
{
    cy_slff_devconfigured = true;
    cy_stc_usb_app_ctxt_t *pUsbApp;
    uint8_t *pActiveCfg, *pIntfDscr, *pEndpDscr;
    uint8_t index, numOfIntf, numOfEndp;
    uint16_t maxPktSize = 0;
    uint32_t endpNumber, dir;
    cy_en_usb_speed_t devSpeed;
    uint32_t dmaBufferSize = SLFF_MAX_BUFFER_SIZE;

    DBG_APP_INFO("USB Set Config Callback\r\n");

    pUsbApp = (cy_stc_usb_app_ctxt_t *)pAppCtxt;
    pUsbApp->devSpeed = Cy_USBD_GetDeviceSpeed(pUsbdCtxt);
    devSpeed = pUsbApp->devSpeed;

    /* Disable optional Low Power Mode transitions. */
    Cy_USBD_LpmDisable(pUsbdCtxt);

    /*
     * Based on type of application as well as how data flows,
     * data wire can be used so initialize datawire.
     */
    Cy_DMA_Enable(pUsbApp->pCpuDw0Base);
    Cy_DMA_Enable(pUsbApp->pCpuDw1Base);

    pActiveCfg = Cy_USB_USBD_GetActiveCfgDscr(pUsbdCtxt);
    if (!pActiveCfg)
    {
        /* Set config should be called when active config value > 0x00. */
        return;
    }
    numOfIntf = Cy_USBD_FindNumOfIntf(pActiveCfg);
    if (numOfIntf == 0x00)
    {
        return;
    }

    for (index = 0x00; index < numOfIntf; index++)
    {
        /* During Set Config command always altSetting 0 will be active. */
        pIntfDscr = Cy_USBD_GetIntfDscr(pUsbdCtxt, index, 0x00);
        if (pIntfDscr == NULL)
        {
            DBG_APP_INFO("pIntfDscrNull\r\n");
            return;
        }

        numOfEndp = Cy_USBD_FindNumOfEndp(pIntfDscr);
        if (numOfEndp == 0x00)
        {
            DBG_APP_INFO("numOfEndp 0\r\n");
            continue;
        }

        pEndpDscr = Cy_USBD_GetEndpDscr(pUsbdCtxt, pIntfDscr);
        while (numOfEndp != 0x00)
        {
            Cy_USB_AppConfigureEndp(pUsbdCtxt, pEndpDscr);
            Cy_USB_AppSetupEndpDmaParams(pAppCtxt, pEndpDscr);

            Cy_USBD_GetEndpNumMaxPktDir(pEndpDscr, &endpNumber, &maxPktSize, &dir);
            numOfEndp--;
            if (devSpeed > CY_USBD_USB_DEV_HS)
            {
                pEndpDscr = (pEndpDscr + (*(pEndpDscr + CY_USB_DSCR_OFFSET_LEN)) + 6);
            }
            else
            {
                pEndpDscr = (pEndpDscr + (*(pEndpDscr + CY_USB_DSCR_OFFSET_LEN)));
            }
        }
    }

    if (devSpeed <= CY_USBD_USB_DEV_HS)
    {
        Cy_App_EnableHsEpIntr(pAppCtxt);
        dmaBufferSize = maxPktSize;
    }

    for(uint8_t devIndex = 0; devIndex < CY_FPGA_MAX_DEVICE_NUM; devIndex++)
    {
        if((1 << devIndex) & CY_FPGA_ACTIVE_DEVICE_MASK)
        {
            Cy_App_UpdateDmaBufferSizeRegister(pUsbApp, devIndex, dmaBufferSize);
        }
    }

    pUsbApp->prevDevState = CY_USB_DEVICE_STATE_CONFIGURED;
    pUsbApp->devState = CY_USB_DEVICE_STATE_CONFIGURED;

    DBG_APP_INFO("AppSetCfgCbEnd Done\r\n");
    return;
} /* end of function */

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
void Cy_App_USBBusResetCallback(void *pAppCtxt, cy_stc_usb_usbd_ctxt_t *pUsbdCtxt,
                                cy_stc_usb_cal_msg_t *pMsg)
{
    cy_stc_usb_app_ctxt_t *pUsbApp;
    uint8_t index;

    pUsbApp = (cy_stc_usb_app_ctxt_t *)pAppCtxt;
    DBG_APP_INFO("USB Bus Reset Callback\r\n");
    /* Stop and destroy the high bandwidth DMA channel if present. To be done before AppInit is called. */
    if (pUsbApp->hbChannelCreated)
    {
        DBG_APP_INFO("Destroying HBDMA Channels..\r\n");
        pUsbApp->hbChannelCreated = false;

        for(index = 0x01; index < (CY_USB_MAX_ENDP_NUMBER); index++ )
        {

            Cy_HBDma_Channel_Disable(pUsbApp->hbBulkInChannel[index]);
            Cy_HBDma_Channel_Destroy(pUsbApp->hbBulkInChannel[index]);
            Cy_HBDma_Channel_Disable(pUsbApp->hbBulkOutChannel[index]);
            Cy_HBDma_Channel_Destroy(pUsbApp->hbBulkOutChannel[index]);
        }
    }

    /*
     * USBD layer takes care of reseting its own data structure as well as
     * takes care of calling CAL reset APIs. Application needs to take care
     * of reseting its own data structure as well as "device function".
     */
    Cy_USB_AppInit(pUsbApp, pUsbdCtxt, pUsbApp->pCpuDmacBase, pUsbApp->pCpuDw0Base, pUsbApp->pCpuDw1Base, pUsbApp->pHbDmaMgrCtxt);
    pUsbApp->devState = CY_USB_DEVICE_STATE_RESET;
    pUsbApp->prevDevState = CY_USB_DEVICE_STATE_RESET;

    if (pUsbdCtxt->devSpeed >= CY_USBD_USB_DEV_SS_GEN1)
    {
#if USB3_LPM_ENABLE
        Cy_USBSS_Cal_LPMDisable(pUsbdCtxt->pSsCalCtxt);
#endif /* USB3_LPM_ENABLE */
    }
    return;
} /* end of function. */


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
void Cy_App_USBBusResetDoneCallback(void *pAppCtxt,
                                    cy_stc_usb_usbd_ctxt_t *pUsbdCtxt,
                                    cy_stc_usb_cal_msg_t *pMsg)
{
    cy_stc_usb_app_ctxt_t *pUsbApp;

    DBG_APP_INFO("USB Bus Reset Done\r\n");

    pUsbApp = (cy_stc_usb_app_ctxt_t *)pAppCtxt;
    pUsbApp->devState = CY_USB_DEVICE_STATE_DEFAULT;
    pUsbApp->prevDevState = pUsbApp->devState;
    return;
} /* end of function. */



/*****************************************************************************
 * Function Name: Cy_App_USBBusSpeedCallback
 *****************************************************************************
 * \brief
 *  Callback function invoked by USBD when speed is identified or 
 *  speed change is detected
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
void Cy_App_USBBusSpeedCallback(void *pAppCtxt, cy_stc_usb_usbd_ctxt_t *pUsbdCtxt,
                                cy_stc_usb_cal_msg_t *pMsg)
{
    cy_stc_usb_app_ctxt_t *pUsbApp;

    pUsbApp = (cy_stc_usb_app_ctxt_t *)pAppCtxt;
    pUsbApp->devState = CY_USB_DEVICE_STATE_DEFAULT;
    pUsbApp->devSpeed = Cy_USBD_GetDeviceSpeed(pUsbdCtxt);
    return;
} /* end of function. */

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
void Cy_App_USBSetupCallback(void *pAppCtxt, cy_stc_usb_usbd_ctxt_t *pUsbdCtxt,
                             cy_stc_usb_cal_msg_t *pMsg)
{
    cy_stc_usb_app_ctxt_t *pUsbApp;
    pUsbApp = (cy_stc_usb_app_ctxt_t *)pAppCtxt;
    uint8_t bRequest, bReqType;
    uint8_t bType, bTarget;
    uint16_t wValue, wIndex, wLength;
    bool isReqHandled = false;
    cy_en_usbd_ret_code_t retStatus = CY_USBD_STATUS_SUCCESS;
    cy_en_usb_endp_dir_t epDir = CY_USB_ENDP_DIR_INVALID;
    cy_stc_app_endp_dma_set_t *pEndpDmaSet;
    uint32_t epNumber;

    DBG_APP_INFO("AppSetupCallback\r\n");

    /* Decode the fields from the setup request. */
    bReqType = pUsbdCtxt->setupReq.bmRequest;
    bType = ((bReqType & CY_USB_CTRL_REQ_TYPE_MASK) >> CY_USB_CTRL_REQ_TYPE_POS);
    bTarget = (bReqType & CY_USB_CTRL_REQ_RECIPENT_OTHERS);
    bRequest = pUsbdCtxt->setupReq.bRequest;
    wValue = pUsbdCtxt->setupReq.wValue;
    wIndex = pUsbdCtxt->setupReq.wIndex;
    wLength = pUsbdCtxt->setupReq.wLength;

    if (bType == CY_USB_CTRL_REQ_STD)
    {
        if (bRequest == CY_USB_SC_SET_FEATURE)
        {
            /* Function Suspend: ACK the request if the device is in configured state in an USB 3.x connection. */
            if ((bTarget == CY_USB_CTRL_REQ_RECIPENT_INTF) && (wValue == 0))
            {
                if ((pUsbApp->devSpeed >= CY_USBD_USB_DEV_SS_GEN1) && (cy_slff_devconfigured))
                    Cy_USBD_SendACkSetupDataStatusStage(pUsbdCtxt);
                else
                    Cy_USB_USBD_EndpSetClearStall(pUsbdCtxt, 0x00, CY_USB_ENDP_DIR_IN, TRUE);

                isReqHandled = true;
            }

            /* SET-FEATURE(EP-HALT) is only supported to facilitate Chapter 9 compliance tests. */
            if ((bTarget == CY_USB_CTRL_REQ_RECIPENT_ENDP) && (wValue == CY_USB_FEATURE_ENDP_HALT))
            {
                epDir = ((wIndex & 0x80UL) ? (CY_USB_ENDP_DIR_IN) : (CY_USB_ENDP_DIR_OUT));
                Cy_USB_USBD_EndpSetClearStall(pUsbdCtxt, ((uint32_t)wIndex & 0x7FUL),
                        epDir, true);

                Cy_USBD_SendACkSetupDataStatusStage(pUsbdCtxt);
                isReqHandled = true;
            }
        }

        if (bRequest == CY_USB_SC_CLEAR_FEATURE)
        {
            /* Function Suspend: ACK the request if the device is in configured state in an USB 3.x connection. */
            if ((bTarget == CY_USB_CTRL_REQ_RECIPENT_INTF) && (wValue == 0))
            {
                if ((pUsbApp->devSpeed >= CY_USBD_USB_DEV_SS_GEN1) && (cy_slff_devconfigured))
                    Cy_USBD_SendACkSetupDataStatusStage(pUsbdCtxt);
                else
                    Cy_USB_USBD_EndpSetClearStall(pUsbdCtxt, 0x00, CY_USB_ENDP_DIR_IN, TRUE);

                isReqHandled = true;
            }

            if ((bTarget == CY_USB_CTRL_REQ_RECIPENT_ENDP) && (wValue == CY_USB_FEATURE_ENDP_HALT))
            {
                epDir = ((wIndex & 0x80UL) ? (CY_USB_ENDP_DIR_IN) : (CY_USB_ENDP_DIR_OUT));
                epNumber = (uint32_t)(wIndex & 0x7FUL);
                DBG_APP_INFO("Clear Feature on EP:0x%x\r\n", wIndex);

                if (epDir == CY_USB_ENDP_DIR_IN) {
                pEndpDmaSet = &(pUsbApp->endpInDma[epNumber]);
                } else {
                pEndpDmaSet = &(pUsbApp->endpOutDma[epNumber]);
                }
                Cy_HBDma_Channel_Reset(&(pEndpDmaSet->hbDmaChannel));
                Cy_USBSS_Cal_ClkStopOnEpRstEnable(pUsbdCtxt->pSsCalCtxt, true);
                Cy_USBD_FlushEndp(pUsbdCtxt, epNumber, epDir);
                Cy_USBD_ResetEndp(pUsbApp->pUsbdCtxt, epNumber, epDir, false);
                Cy_USB_USBD_EndpSetClearStall(pUsbdCtxt, epNumber, epDir, false);
                Cy_USBSS_Cal_ClkStopOnEpRstEnable(pUsbdCtxt->pSsCalCtxt, false);
                Cy_HBDma_Channel_Enable(&(pEndpDmaSet->hbDmaChannel),0);

                Cy_USBD_SendACkSetupDataStatusStage(pUsbdCtxt);
                isReqHandled = true;
            }
        }
        DBG_APP_INFO("CY_USB_CTRL_REQ_STD\r\n");
    }

    if (bType == CY_USB_CTRL_REQ_VENDOR)
    {
        if (retStatus == CY_USBD_STATUS_SUCCESS)
            isReqHandled = true;
    }

    /* SET_SEL request is supposed to have an OUT data phase of 6 bytes. */
    if ((bRequest == CY_USB_SC_SET_SEL) && (wLength == 6))
    {
        DBG_APP_INFO("SET_SEL rqt\r\n");
        retStatus = Cy_USB_USBD_RecvEndp0Data(pUsbdCtxt, (uint8_t *)SetSelDataBuffer, wLength);
        DBG_APP_INFO("EP0 recv stat: %d, Data=%x:%x\r\n", retStatus, SetSelDataBuffer[0], SetSelDataBuffer[1]);
        isReqHandled = true;
    }

#if USE_WINUSB
        /* Handle Microsoft OS String Descriptor request. */
        if ((bTarget == CY_USB_CTRL_REQ_RECIPENT_DEVICE) &&
                (bRequest == CY_USB_SC_GET_DESCRIPTOR) &&
                (wValue == ((CY_USB_STRING_DSCR << 8) | 0xEE))) {

            /* Make sure we do not send more data than requested. */
            if (wLength > glOsString[0]) {
                wLength = glOsString[0];
            }

            DBG_APP_INFO("OSString\r\n");
            retStatus = Cy_USB_USBD_SendEndp0Data(pUsbdCtxt, (uint8_t *)glOsString, wLength);
            if(retStatus == CY_USBD_STATUS_SUCCESS) {
                isReqHandled = true;
            }
        }

        /* Handle OS Compatibility and OS Feature requests */
        if (bRequest == MS_VENDOR_CODE) {
            if (wIndex == 0x04) {

                if (wLength > *((uint16_t *)glOsCompatibilityId)) {
                    wLength = *((uint16_t *)glOsCompatibilityId);
                }

                DBG_APP_INFO("OSCompat\r\n");
                retStatus = Cy_USB_USBD_SendEndp0Data(pUsbdCtxt, (uint8_t *)glOsCompatibilityId, wLength);
                if(retStatus == CY_USBD_STATUS_SUCCESS) {
                    isReqHandled = true;
                }
            }
            else if (wIndex == 0x05) {

                if (wLength > *((uint16_t *)glOsFeature)) {
                    wLength = *((uint16_t *)glOsFeature);
                }

                DBG_APP_INFO("OSFeature\r\n");
                retStatus = Cy_USB_USBD_SendEndp0Data(pUsbdCtxt, (uint8_t *)glOsFeature, wLength);
                if(retStatus == CY_USBD_STATUS_SUCCESS) {
                    isReqHandled = true;
                }
            }
        }

#endif /* USE_WINUSB */


    /* If Request is not handled by the callback, Stall the command */
    if (!isReqHandled)
    {
        Cy_USB_USBD_EndpSetClearStall(pUsbdCtxt, 0x00, CY_USB_ENDP_DIR_IN, TRUE);
    }
} /* end of function. */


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
void Cy_App_USBSuspendCallback(void *pAppCtxt, cy_stc_usb_usbd_ctxt_t *pUsbdCtxt,
                               cy_stc_usb_cal_msg_t *pMsg)
{
    cy_stc_usb_app_ctxt_t *pUsbApp;

    pUsbApp = (cy_stc_usb_app_ctxt_t *)pAppCtxt;
    pUsbApp->prevDevState = pUsbApp->devState;
    pUsbApp->devState = CY_USB_DEVICE_STATE_SUSPEND;
} /* end of function. */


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
void Cy_App_USBResumeCallback(void *pAppCtxt, cy_stc_usb_usbd_ctxt_t *pUsbdCtxt,
                              cy_stc_usb_cal_msg_t *pMsg)
{
    cy_stc_usb_app_ctxt_t *pUsbApp;
    cy_en_usb_device_state_t tempState;

    pUsbApp = (cy_stc_usb_app_ctxt_t *)pAppCtxt;

    tempState = pUsbApp->devState;
    pUsbApp->devState = pUsbApp->prevDevState;
    pUsbApp->prevDevState = tempState;
    return;
} /* end of function. */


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
void Cy_App_USBSetIntfCallback(void *pAppCtxt, cy_stc_usb_usbd_ctxt_t *pUsbdCtxt,
                               cy_stc_usb_cal_msg_t *pMsg)
{
    cy_stc_usb_setup_req_t *pSetupReq;
    uint8_t intfNum, altSetting;
    int8_t numOfEndp;
    uint8_t *pIntfDscr, *pEndpDscr;
    uint32_t endpNumber;
    cy_en_usb_endp_dir_t endpDirection;
    cy_stc_usb_app_ctxt_t *pUsbApp = (cy_stc_usb_app_ctxt_t *)pAppCtxt;

    DBG_APP_INFO("AppSetIntfCallback Start\r\n");
    pSetupReq = &(pUsbdCtxt->setupReq);
    /*
     * Get interface and alt setting info. If new setting same as previous
     * then return.
     * If new alt setting came then first Unconfigure previous settings
     * and then configure new settings.
     */
    intfNum = pSetupReq->wIndex;
    altSetting = pSetupReq->wValue;

    if (altSetting == pUsbApp->prevAltSetting)
    {
        DBG_APP_INFO("SameAltSetting\r\n");
        Cy_USB_USBD_EndpSetClearStall(pUsbdCtxt, 0x00, CY_USB_ENDP_DIR_IN, TRUE);
        return;
    }

    /* New altSetting is different than previous one so unconfigure previous. */
    pIntfDscr = Cy_USBD_GetIntfDscr(pUsbdCtxt, intfNum, pUsbApp->prevAltSetting);
    DBG_APP_INFO("unconfigPrevAltSet\r\n");
    if (pIntfDscr == NULL)
    {
        DBG_APP_INFO("pIntfDscrNull\r\n");
        return;
    }
    numOfEndp = Cy_USBD_FindNumOfEndp(pIntfDscr);
    if (numOfEndp == 0x00)
    {
        DBG_APP_INFO("SetIntf:prevNumEp 0\r\n");
    }
    else
    {
        pEndpDscr = Cy_USBD_GetEndpDscr(pUsbdCtxt, pIntfDscr);
        while (numOfEndp != 0x00)
        {
            if (*(pEndpDscr + CY_USB_ENDP_DSCR_OFFSET_ADDRESS) & 0x80)
            {
                endpDirection = CY_USB_ENDP_DIR_IN;
            }
            else
            {
                endpDirection = CY_USB_ENDP_DIR_OUT;
            }
            endpNumber =
                (uint32_t)((*(pEndpDscr + CY_USB_ENDP_DSCR_OFFSET_ADDRESS)) & 0x7F);

            /* with FALSE, unconfgure previous settings. */
            Cy_USBD_EnableEndp(pUsbdCtxt, endpNumber, endpDirection, FALSE);

            numOfEndp--;
            pEndpDscr = (pEndpDscr + (*(pEndpDscr + CY_USB_DSCR_OFFSET_LEN)));
        }
    }

    /* Now take care of different config with new alt setting. */
    pUsbApp->prevAltSetting = altSetting;
    pIntfDscr = Cy_USBD_GetIntfDscr(pUsbdCtxt, intfNum, altSetting);
    if (pIntfDscr == NULL)
    {
        DBG_APP_INFO("pIntfDscrNull\r\n");
        return;
    }

    numOfEndp = Cy_USBD_FindNumOfEndp(pIntfDscr);
    if (numOfEndp == 0x00)
    {
        DBG_APP_INFO("SetIntf:numEp 0\r\n");
    }
    else
    {
        pUsbApp->prevAltSetting = altSetting;
        pEndpDscr = Cy_USBD_GetEndpDscr(pUsbdCtxt, pIntfDscr);
        while (numOfEndp != 0x00)
        {
            Cy_USB_AppConfigureEndp(pUsbdCtxt, pEndpDscr);
            Cy_USB_AppSetupEndpDmaParams(pAppCtxt, pEndpDscr);
            numOfEndp--;
            pEndpDscr = (pEndpDscr + (*(pEndpDscr + CY_USB_DSCR_OFFSET_LEN)));
        }
    }

    DBG_APP_INFO("AppSetIntfCallback done\r\n");
    return;
}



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
void Cy_App_USBSlpCallback(void *pUsbApp, cy_stc_usb_usbd_ctxt_t *pUsbdCtxt,
                           cy_stc_usb_cal_msg_t *pMsg)
{
    cy_stc_usb_app_ctxt_t *pAppCtxt;
    pAppCtxt = (cy_stc_usb_app_ctxt_t *)pUsbApp;
    if (pMsg->type == CY_USB_CAL_MSG_OUT_SLP) {
            Cy_HBDma_Mgr_HandleUsbShortInterrupt(pAppCtxt->pHbDmaMgrCtxt, (pMsg->data[0] & 0x7FU), pMsg->data[1]);
    }
} /* end of function. */



/*****************************************************************************
 * Function Name: Cy_USB_AppInitDmaIntr
 *****************************************************************************
 * \brief
 *  Initialize DataWire interrupt for USBHS endpoints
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
void Cy_USB_AppInitDmaIntr(uint32_t endpNumber, cy_en_usb_endp_dir_t endpDirection,
                           cy_israddress userIsr)
{
    cy_stc_sysint_t intrCfg;
    if ((endpNumber > 0) && (endpNumber < CY_USB_MAX_ENDP_NUMBER))
    {
        intrCfg.intrPriority = 5;
        if (endpDirection == CY_USB_ENDP_DIR_IN)
        {
            /* DW1 channels 0 onwards are used for IN endpoints. */
            intrCfg.intrSrc =
                (IRQn_Type)(cpuss_interrupts_dw1_0_IRQn + endpNumber);
        }
        else
        {
            /* DW0 channels 0 onwards are used for OUT endpoints. */
            intrCfg.intrSrc =
                (IRQn_Type)(cpuss_interrupts_dw0_0_IRQn + endpNumber);
        }

        if (userIsr != NULL)
        {
            /* If an ISR is provided, register it and enable the interrupt. */
            Cy_SysInt_Init(&intrCfg, userIsr);
            NVIC_EnableIRQ(intrCfg.intrSrc);
        }
        else
        {
            /* ISR is NULL. Disable the interrupt. */
            NVIC_DisableIRQ(intrCfg.intrSrc);
        }
    }
}


/*****************************************************************************
 * Function Name: Cy_USB_AppClearDmaInterrupt
 *****************************************************************************
 * \brief
 *  Clear DataWire interrupt for USBHS endpoints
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
void Cy_USB_AppClearDmaInterrupt(cy_stc_usb_app_ctxt_t *pAppCtxt,
                                 uint32_t endpNumber, cy_en_usb_endp_dir_t endpDirection)
{
    if ((pAppCtxt != NULL) && (endpNumber > 0) &&
            (endpNumber < CY_USB_MAX_ENDP_NUMBER)) {
        if (endpDirection == CY_USB_ENDP_DIR_IN) {
            Cy_USBHS_App_ClearDmaInterrupt(&(pAppCtxt->endpInDma[endpNumber]));
        } else  {
            Cy_USBHS_App_ClearDmaInterrupt(&(pAppCtxt->endpOutDma[endpNumber]));
        }
    }
}

/* [] END OF FILE */
