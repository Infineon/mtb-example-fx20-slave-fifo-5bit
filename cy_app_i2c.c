/***************************************************************************//**
* \file cy_usb_i2c.c
* \version 1.0
*
* Implements the I2C data handling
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


#include "cy_pdl.h"
#include "cy_debug.h"
#include "cy_app_i2c.h"
#include "cy_app_utils.h"
#include "cy_usb_app.h"

cy_stc_scb_i2c_context_t I2C_context;

/* Thread mapping for 32 devices
 * Dev 0,2,4,...14      - Thread 0
 * Dev 1,3,5....13      - Thread 1
 * Dev 16,18,20,..30    - Thread 2
 * Dev 17,19,21,..29    - Thread 3
 * Devices 15 and 31 are not used.
 */
                                                /* Dev 0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15*/
uint8_t glDevThreadLookup[CY_FPGA_MAX_DEVICE_NUM] = {    0,1,0,1,0,1,0,1,0,1,0 ,1 ,0 ,1 ,0 ,0,
                                                /* Dev 16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31*/
                                                       2 ,3 ,2 ,3 ,2 ,3 ,2 ,3 ,2 ,3 ,2 ,3 ,2 ,3 ,2 ,0
                                                    };

uint8_t glDevSocketLookup[CY_FPGA_MAX_DEVICE_NUM] = {
                                             /* Dev 0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15*/
                                                    0,0,1,1,2,2,3,3,4,4,5 ,5 ,6 ,6 ,7 ,0,
                                             /* Dev 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31*/
                                                    0 , 0 , 1 , 1 , 2 , 2 , 3 , 3 , 4 , 4 , 5 , 5 , 6 , 6 , 7 , 0
                                                    };

/*****************************************************************************
 * Function Name: Cy_I2C_MasterRead
 *****************************************************************************
 * Summary:
 *  Low level function for reading data from I2C slave
 *
 * Parameters:
 *  \param base
 *  I2C SCB base address
 *  \param dev_addr
 *  I2C slave device address
 *  \param data
 *  Pointer to data buffer
 *  \param size
 *  Data size (in bytes)
 *  \param send_stop
 *  Set to true to send stop condition else false
 *
 * Return:
 *  cy_en_scb_i2c_status_t - I2C operation status
 ****************************************************************************/
cy_en_scb_i2c_status_t Cy_I2C_MasterRead(CySCB_Type *base, uint16_t dev_addr, uint8_t *data,
                        uint16_t size, bool send_stop)
{
    uint32_t timeout = 0;

    cy_en_scb_i2c_command_t ack = CY_SCB_I2C_ACK;

    /* Start transaction, send dev_addr */
    cy_en_scb_i2c_status_t status = (I2C_context.state == CY_SCB_I2C_IDLE)
        ? Cy_SCB_I2C_MasterSendStart(base, dev_addr, CY_SCB_I2C_READ_XFER, timeout,  &I2C_context)
        : Cy_SCB_I2C_MasterSendReStart(base, dev_addr, CY_SCB_I2C_READ_XFER, timeout,  &I2C_context);

    if (status == CY_SCB_I2C_SUCCESS)
    {
        while (size > 0) {
            if (size == 1)
            {
                ack = CY_SCB_I2C_NAK;
            }
            status = Cy_SCB_I2C_MasterReadByte(base, ack, (uint8_t *)data, timeout,  &I2C_context);
            if (status != CY_SCB_I2C_SUCCESS)
            {
                break;
            }
            --size;
            ++data;
        }
    }

    if (send_stop)
    {
        /* SCB in I2C mode is very time sensitive. In practice we have to request STOP after */
        /* each block, otherwise it may break the transmission */
        Cy_SCB_I2C_MasterSendStop(base, timeout,  &I2C_context);
    }
    return status;
} //End of Cy_I2C_MasterRead()

/*****************************************************************************
 * Function Name: Cy_I2C_MasterWrite
 *****************************************************************************
 * Summary:
 *  Low level function for writing data to I2C slave
 *
 * Parameters:
 *  \param base
 *  I2C SCB base address
 *  \param dev_addr
 *  I2C slave device address
 *  \param data
 *  Pointer to data buffer
 *  \param size
 *  Data size (in bytes)
 *  \param send_stop
 *  Set to true to send stop condition else false
 *
 * Return:
 *  cy_en_scb_i2c_status_t - I2C operation status
 ****************************************************************************/
cy_en_scb_i2c_status_t Cy_I2C_MasterWrite(CySCB_Type *base, uint16_t dev_addr, const uint8_t *data,
                                            uint16_t size, bool send_stop)
{
    /* Clean-up hardware before transfer. Note RX FIFO is empty at here. */
    Cy_SCB_ClearMasterInterrupt(base, CY_SCB_I2C_MASTER_INTR_ALL);
    Cy_SCB_ClearTxFifo(base);
    cy_en_scb_i2c_status_t status;
    status = (I2C_context.state == CY_SCB_I2C_IDLE)
        ? Cy_SCB_I2C_MasterSendStart(base, dev_addr, CY_SCB_I2C_WRITE_XFER, 0, &I2C_context)
        : Cy_SCB_I2C_MasterSendReStart(base, dev_addr, CY_SCB_I2C_WRITE_XFER,0, &I2C_context);

    if (status == CY_SCB_I2C_SUCCESS)
    {
        while (size > 0)
        {
            status = Cy_SCB_I2C_MasterWriteByte(base, *data, 0, &I2C_context);
            if (status != CY_SCB_I2C_SUCCESS)
            {
                break;
            }
            --size;
            ++data;
        }
    }

    if (send_stop)
    {
        /* SCB in I2C mode is very time sensitive. In practice we have to request STOP after */
        /* each block, otherwise it may break the transmission */
        Cy_SCB_I2C_MasterSendStop(base, 0, &I2C_context);
    }

    return status;
}// End of Cy_I2C_MasterWrite()

/*****************************************************************************
 * Function Name: Cy_I2C_Read
 *****************************************************************************
 * Summary:
 *  Function to read data from I2C slave
 *
 * Parameters:
 *  \param slaveAddress
 *  7-bit I2C slave address
 *  \param registerAddress
 *  I2C slave register address
 *  \param data
 *  Pointer to data receive buffer
 *  \param addressWidth
 *  Address size (in bytes)
 *  \param dataWidth
 *  Data size (in bytes)
 *
 * Return:
 *  cy_en_scb_i2c_status_t - I2C operation status
 ****************************************************************************/
cy_en_scb_i2c_status_t Cy_I2C_Read (uint16_t slaveAddress,uint16_t registerAddress,
                    uint8_t *data,
                    uint8_t addressWidth,
                    uint8_t dataWidth)
{
    cy_en_scb_i2c_status_t  status = CY_SCB_I2C_SUCCESS;
    uint8_t mem_addr_buf[2];
    if (addressWidth == 1)
    {
        mem_addr_buf[0] = (uint8_t)registerAddress;
    }
    else if (addressWidth == 2)
    {
        mem_addr_buf[0] = (uint8_t)(registerAddress >> 8);
        mem_addr_buf[1] = (uint8_t)registerAddress;
    }
    else
    {
        return CY_SCB_I2C_BAD_PARAM;
    }
    status = Cy_I2C_MasterWrite(SCB0, slaveAddress, mem_addr_buf, addressWidth, true);
    if(status ==  CY_SCB_I2C_SUCCESS)
        status = Cy_I2C_MasterRead(SCB0, slaveAddress, data, dataWidth, true);
   return status;
} //End of Cy_I2C_Read()

/*****************************************************************************
 * Function Name: Cy_I2C_Write_Byte
 *****************************************************************************
 * Summary:
 *  Function to write data to I2C slave
 *
 * Parameters:
 *  \param slaveAddress
 *  7-bit I2C slave address
 *  \param registerAddress
 *  I2C slave register address
 *  \param data
 *  Data to write
 *  \param addressWidth
 *  Address size (in bytes)
 *  \param dataWidth
 *  Data size (in bytes)
 *  \param verbose
 *  Enable/disable verbose logging
 *
 * Return:
 *  cy_en_scb_i2c_status_t - I2C operation status
 ****************************************************************************/
cy_en_scb_i2c_status_t Cy_I2C_Write_Byte (uint16_t slaveAddress,uint16_t registerAddress,
                    uint8_t data,
                    uint8_t addressWidth,
                    bool verbose)
{
    int i = 0 , data_size = 0;
    cy_en_scb_i2c_status_t  status = CY_SCB_I2C_SUCCESS;
    uint8_t scb0_i2c_buffer[I2C_BUFF_SIZE];

    if (verbose)
    {
      DBG_APP_INFO("Cy_USB_I2CWrite [Slave=0x%x, RegAddr=0x%x, Data=0x%x]\r\n",
                   slaveAddress, registerAddress, data);
    }

    memset(scb0_i2c_buffer, 0, sizeof(scb0_i2c_buffer));
    if(2 == addressWidth) {
        scb0_i2c_buffer[i++] = CY_USB_GET_MSB(registerAddress);
        scb0_i2c_buffer[i++] = CY_USB_GET_LSB(registerAddress);
    }
    else if(1 == addressWidth) {
        scb0_i2c_buffer[i++] = CY_USB_GET_LSB(registerAddress);
    }

    scb0_i2c_buffer[i++] = data;

    data_size = (addressWidth + 1);
    for( i = 0; i < 3; i++)
    {
        status = Cy_I2C_MasterWrite(SCB0, slaveAddress,&scb0_i2c_buffer[0],data_size,true);
        if(false == status)
        {
            break;
        }
        Cy_SysLib_DelayUs(100);
    }

    return status;

} //End of Cy_I2C_Write_Byte()

/*****************************************************************************
 * Function Name: Cy_FPGAGetVersion
 *****************************************************************************
 * Summary:
 *  Function to read FPGA version
 *
 * Parameters:
 *  \param pAppCtxt
 *  Application layer context pointer
 *
 * Return:
 *  cy_en_scb_i2c_status_t - I2C operation status
 ****************************************************************************/
cy_en_scb_i2c_status_t Cy_FPGAGetVersion(cy_stc_usb_app_ctxt_t *pAppCtxt)
{
    cy_en_scb_i2c_status_t status = CY_SCB_I2C_SUCCESS;
    uint8_t fpgaVersion = 0;

    status = Cy_I2C_Read(FPGASLAVE_ADDR, FPGA_MAJOR_VERSION_ADDRESS, &fpgaVersion,
                           FPGA_I2C_ADDRESS_WIDTH, FPGA_I2C_DATA_WIDTH);
    ASSERT_NON_BLOCK(status == CY_SCB_I2C_SUCCESS, status);

    DBG_APP_INFO("FPGA version: %x\r\n", fpgaVersion);

    return status;
} /* End of Cy_FPGAGetVersion() */

/*****************************************************************************
 * Function Name: Cy_I2C_MasterISR
 *****************************************************************************
 * Summary:
 *  I2C master interrupt service routine
 *
 * Parameters:
 *  void
 *
 * Return:
 *  void
 ****************************************************************************/
void Cy_I2C_MasterISR(void)
{
    Cy_SCB_I2C_Interrupt(SCB0, &I2C_context);
}

/*****************************************************************************
 * Function Name: ConfigureSCB0Clock
 *****************************************************************************
 * \brief
 *  Configure the I2C clock for SCB0
 *
 * Parameters:
 *  \param scbIndex
 *  SCB Index
 *
 * Return:
 *  void
 *****************************************************************************/
void ConfigureSCB0Clock(uint8_t scbIndex)
{
	/* Get the PERI clock frequency for the platform. */
	uint32_t hfClkFreq = Cy_SysClk_ClkPeriGetFrequency();

	/* Configure PERI 16 bit clock divider#3 for 3 MHz operation and enable it. */
	switch (hfClkFreq)
	{
		case 50000000UL:
			/* Divide 50 MHz by 16 to get 3 MHz. */
			Cy_SysClk_PeriphSetDivider(CY_SYSCLK_DIV_16_BIT, 3, 15);
			break;

		case 60000000UL:
			/* Divide 60 MHz by 20 to get 3 MHz. */
			Cy_SysClk_PeriphSetDivider(CY_SYSCLK_DIV_16_BIT, 3, 19);
			break;

		case 75000000UL:
			/* Divide 75 MHz by 25 to get 3 MHz. */
			Cy_SysClk_PeriphSetDivider(CY_SYSCLK_DIV_16_BIT, 3, 24);
			break;

		case 100000000UL:
			/* Divide 100 MHz by 33 to get 3 MHz. */
			Cy_SysClk_PeriphSetDivider(CY_SYSCLK_DIV_16_BIT, 3, 32);
			break;

		default:
			break;
	}

    DBG_APP_INFO("scbIndex %d hfClkFreq%d \n\r",0,hfClkFreq);

    Cy_SysClk_PeriphEnableDivider (CY_SYSCLK_DIV_16_BIT, 3);
    Cy_SysLib_DelayUs (10);

    /* Connect the PERI clock to the SCB input. */
    Cy_SysClk_PeriphAssignDivider((en_clk_dst_t)(PCLK_SCB0_CLOCK + 0), CY_SYSCLK_DIV_16_BIT, 3);
} //End of ConfigureSCB0Clock

/*****************************************************************************
 * Function Name: Cy_I2C_MasterEvent
 *****************************************************************************
 * \brief
 *  I2C master event callback function, handling various I2C master events
 *
 * Parameters:
 *  \param events
 *  I2C master events
 *
 * Return:
 *  void
 *****************************************************************************/
void Cy_I2C_MasterEvent(uint32_t events)
{
    switch (events)
    {
    case CY_SCB_I2C_MASTER_WR_IN_FIFO_EVENT:
        break;
    case CY_SCB_I2C_MASTER_WR_CMPLT_EVENT:
        break;
    case CY_SCB_I2C_MASTER_RD_CMPLT_EVENT:
        break;
    case CY_SCB_I2C_MASTER_ERR_EVENT:
        break;
    default:
        break;
    }
} //End of Cy_I2C_MasterEvent()

/*****************************************************************************
 * Function Name: Cy_USB_I2CInit
 *****************************************************************************
 * \brief
 *  I2C Master initialization function
 *
 * Parameters:
 *  void
 *
 * Return:
 *  void
 *****************************************************************************/
void Cy_USB_I2CInit (void)
{
    cy_stc_gpio_pin_config_t    pinCfg;
    cy_stc_scb_i2c_config_t     i2cCfg;
    cy_stc_sysint_t             intrCfg;
    static uint32_t dataRate;
    static uint32_t dataClock;

    Cy_SCB_I2C_DeInit(SCB0);

    ConfigureSCB0Clock(0);
    memset ((void *)&pinCfg, 0, sizeof(pinCfg));
    memset ((void *)&i2cCfg, 0, sizeof(i2cCfg));

    /* Configure SCB0 pins (P10.0 and P10.1) in Open-Drain drive mode. */
    pinCfg.driveMode = CY_GPIO_DM_OD_DRIVESLOW;
    pinCfg.hsiom     = P10_0_SCB0_I2C_SCL;
    Cy_GPIO_Pin_Init(P10_0_PORT, P10_0_PIN, &pinCfg);

    pinCfg.hsiom     = P10_1_SCB0_I2C_SDA;
    Cy_GPIO_Pin_Init(P10_1_PORT, P10_1_PIN, &pinCfg);

    i2cCfg.i2cMode = CY_SCB_I2C_MASTER;
    i2cCfg.useRxFifo = true;
    i2cCfg.useTxFifo = true;
    i2cCfg.slaveAddress = FPGASLAVE_ADDR;
    i2cCfg.slaveAddressMask = 0x0;
    i2cCfg.lowPhaseDutyCycle = 7;
    i2cCfg.highPhaseDutyCycle = 5;

    Cy_SCB_I2C_Init (SCB0, &i2cCfg, &I2C_context);

    dataClock = Cy_SysClk_PeriphGetFrequency(CY_SYSCLK_DIV_16_BIT, 3);
    dataRate = Cy_SCB_I2C_SetDataRate(SCB0, I2C_DATARATE, I2C_INCLK_TARGET_FREQ);
    /* Register interrupt handler for SCB-I2C. */
    DBG_APP_INFO("I2C dataClock: %d\r\n", dataClock);
    DBG_APP_INFO("I2C dataRate: %d\r\n", dataRate);
    if ((dataRate > I2C_DATARATE) || (dataRate == 0U))
    {
        /* Can not reach desired data rate */
        while(1);
    }
    Cy_SCB_ClearRxFifo(SCB0);
    Cy_SCB_ClearTxFifo(SCB0);

    Cy_SCB_I2C_RegisterEventCallback(SCB0,(cy_cb_scb_i2c_handle_events_t) Cy_I2C_MasterEvent,
                                    &I2C_context);

    intrCfg.intrSrc = (IRQn_Type) scb_0_interrupt_IRQn;
    intrCfg.intrPriority = 1u;
    Cy_SysInt_Init(&intrCfg, Cy_I2C_MasterISR);

    /*  Enable interrupt and I2C block */
    NVIC_EnableIRQ((IRQn_Type)scb_0_interrupt_IRQn);

    Cy_SCB_I2C_Enable (SCB0);

} //End of Cy_USB_I2CInit()

/*****************************************************************************
 * Function Name: Cy_App_ConfigFpgaDeviceInstance
 *****************************************************************************
 * \brief
 *  Configures FPGA device instance with thread and socket mapping
 *
 * Parameters:
 *  \param pAppCtxt
 *  Application context pointer
 *  \param devIndex
 *  Device index to configure (0-31)
 *  \param outEnable
 *  Enable/disable OUT endpoint for this device
 *
 * Return:
 *  void
 *****************************************************************************/
void Cy_App_ConfigFpgaDeviceInstance(cy_stc_usb_app_ctxt_t *pAppCtxt, uint8_t devIndex, bool outEnable)
{
    cy_en_scb_i2c_status_t status = CY_SCB_I2C_SUCCESS;
    uint8_t deviceBaseAddress = DEVICE0_OFFSET + (DEVICE_ADDRESS_OFFSET * devIndex);

    DBG_APP_INFO("Configuring FPGA Dev Index:%d,OutEnable:%d\r\n",devIndex,outEnable);

    status = Cy_I2C_Write_Byte(FPGASLAVE_ADDR,  deviceBaseAddress + FPGA_DEVICE_STREAM_ENABLE_ADDRESS,
            outEnable?(STREAM_DISABLE|SLFIFO_OUT_ENABLE):STREAM_DISABLE,
            FPGA_I2C_ADDRESS_WIDTH,  true);
    ASSERT_NON_BLOCK(status == CY_SCB_I2C_SUCCESS,  status);

    status = Cy_I2C_Write_Byte(FPGASLAVE_ADDR, deviceBaseAddress + FPGA_DEVICE_THREAD_INFO,
            glDevThreadLookup[devIndex], FPGA_I2C_ADDRESS_WIDTH,  true);
    ASSERT_NON_BLOCK(status == CY_SCB_I2C_SUCCESS,  status);

    status = Cy_I2C_Write_Byte(FPGASLAVE_ADDR, deviceBaseAddress + FPGA_DEVICE_SOCKET_INFO,
            glDevSocketLookup[devIndex], FPGA_I2C_ADDRESS_WIDTH,  true);
    ASSERT_NON_BLOCK(status == CY_SCB_I2C_SUCCESS,  status);

    status = Cy_I2C_Write_Byte(FPGASLAVE_ADDR, deviceBaseAddress + FPGA_DEVICE_BUFFER_SIZE_LSB,
            CY_USB_GET_LSB(FPGA_DMA_BUFFER_SIZE), FPGA_I2C_ADDRESS_WIDTH,  true);
    ASSERT_NON_BLOCK(status == CY_SCB_I2C_SUCCESS,  status);

    status = Cy_I2C_Write_Byte(FPGASLAVE_ADDR, deviceBaseAddress + FPGA_DEVICE_BUFFER_SIZE_MSB,
            CY_USB_GET_MSB(FPGA_DMA_BUFFER_SIZE), FPGA_I2C_ADDRESS_WIDTH, true);
    ASSERT_NON_BLOCK(status == CY_SCB_I2C_SUCCESS,  status);
    if (!outEnable)
    {
        status = Cy_I2C_Write_Byte(FPGASLAVE_ADDR,  deviceBaseAddress + FPGA_DEVICE_STREAM_ENABLE_ADDRESS,
                STREAM_ENABLE,
                FPGA_I2C_ADDRESS_WIDTH,  true);
    }
    ASSERT_NON_BLOCK(status == CY_SCB_I2C_SUCCESS,  status);
}



/*****************************************************************************
 * Function Name: Cy_App_UpdateDMABufferSize
 *****************************************************************************
 * \brief
 *  Configures the configured DMA buffer size for the specified FPGA device instance
 *
 * Parameters:
 *  \param pAppCtxt
 *  Application context pointer
 *  \param devIndex
 *  Device index to configure (0-31)
 *  \param bufferSize
 *  Specify the buffer size in bytes
 *
 * Return:
 *  void
 *****************************************************************************/
void Cy_App_UpdateDmaBufferSizeRegister(cy_stc_usb_app_ctxt_t *pAppCtxt, uint8_t devIndex, uint32_t bufferSize)
{
    cy_en_scb_i2c_status_t status = CY_SCB_I2C_SUCCESS;
    uint8_t deviceBaseAddress = DEVICE0_OFFSET + (DEVICE_ADDRESS_OFFSET * devIndex);
    DBG_APP_INFO("FPGA Dev Index:%d,BufferSize:0x%d\r\n",devIndex,bufferSize);

    status = Cy_I2C_Write_Byte(FPGASLAVE_ADDR, deviceBaseAddress + FPGA_DEVICE_BUFFER_SIZE_LSB,
            CY_USB_GET_LSB(bufferSize), FPGA_I2C_ADDRESS_WIDTH,  true);
    ASSERT_NON_BLOCK(status == CY_SCB_I2C_SUCCESS,  status);

    status = Cy_I2C_Write_Byte(FPGASLAVE_ADDR, deviceBaseAddress + FPGA_DEVICE_BUFFER_SIZE_MSB,
            CY_USB_GET_MSB(bufferSize), FPGA_I2C_ADDRESS_WIDTH, true);
    ASSERT_NON_BLOCK(status == CY_SCB_I2C_SUCCESS,  status);
    
}

/*****************************************************************************
 * Function Name: Cy_App_SetDeviceStreamCtrl
 *****************************************************************************
 * \brief
 *  Enables or disables streaming for a specific FPGA device
 *
 * Parameters:
 *  \param pAppCtxt
 *  Application context pointer
 *  \param deviceIndex
 *  Device index to control (0-31)
 *  \param enable
 *  Enable/disable streaming for this device
 *
 * Return:
 *  void
 *****************************************************************************/
void Cy_App_SetDeviceStreamCtrl(cy_stc_usb_app_ctxt_t *pAppCtxt, uint8_t deviceIndex, bool enable)
{
    cy_en_scb_i2c_status_t status = CY_SCB_I2C_SUCCESS;
    uint8_t deviceBaseAddress = DEVICE0_OFFSET + (DEVICE_ADDRESS_OFFSET * deviceIndex);

    DBG_APP_TRACE("Stream:%d Dev:%d\r\n",enable, deviceIndex);
    status = Cy_I2C_Write_Byte(FPGASLAVE_ADDR,  deviceBaseAddress + FPGA_DEVICE_STREAM_ENABLE_ADDRESS,
            enable?(SLFIFO_OUT_ENABLE|STREAM_ENABLE):(SLFIFO_OUT_ENABLE|STREAM_DISABLE),
            FPGA_I2C_ADDRESS_WIDTH, false);
    ASSERT_NON_BLOCK(status == CY_SCB_I2C_SUCCESS,  status);
}

/*****************************************************************************
 * Function Name: Cy_App_ConfigFpgaRegisters
 *****************************************************************************
 * \brief
 *  Configures FPGA registers to enable device instances for loopback pairs
 *
 * Parameters:
 *  \param pAppCtxt
 *  Application context pointer
 *
 * Return:
 *  void
 *****************************************************************************/
void Cy_App_ConfigFpgaRegisters(cy_stc_usb_app_ctxt_t *pAppCtxt)
{
    cy_en_scb_i2c_status_t status = CY_SCB_I2C_SUCCESS;

    /* Each FPGA has support for 16 loopback pairs (ie. total 32 transfer instances)
     * The below registers enable these individual instances by setting a '1' to the
     * appropriate bit position.
     * Device mapping should be understood as below:
     * Device 0 in FPGA corresponds to one sending data on Thread 0, Socket 0
     * Device 1 in FPGA corresponds to one sending data on Thread 1, Socket 0
     * Device 2 in FPGA corresponds to one sending data on Thread 0, Socket 1
     * Device 3 in FPGA corresponds to one sending data on Thread 1, Socket 1
     * Device 4 in FPGA corresponds to one sending data on Thread 0, Socket 2
     * Device 5 in FPGA corresponds to one sending data on Thread 1, Socket 2
     * Device 6 in FPGA corresponds to one sending data on Thread 0, Socket 3
     * Device 7 in FPGA corresponds to one sending data on Thread 1, Socket 3
     * .
     * .
     * Device 16 in FPGA corresponds to one receiving data from Thread 2, Socket 0
     * Device 17 in FPGA corresponds to one receiving data from Thread 3, Socket 0
     * Device 18 in FPGA corresponds to one receiving data from Thread 2, Socket 1
     * Device 19 in FPGA corresponds to one receiving data from Thread 3, Socket 1
     * Device 20 in FPGA corresponds to one receiving data from Thread 2, Socket 2
     * Device 21 in FPGA corresponds to one receiving data from Thread 3, Socket 2
     * Device 22 in FPGA corresponds to one receiving data from Thread 2, Socket 3
     * Device 23 in FPGA corresponds to one receiving data from Thread 3, Socket 3
     *
     * Loopback pairs are configured as follows in the FPGA implementation:
     * Device 16 is configured to loopback the data to Device 0
     * Device 17 is configured to loopback the data to Device 1..and so on.
     * * */

    /*Enable device 0 - 7*/
    status = Cy_I2C_Write_Byte(FPGASLAVE_ADDR, FPGA_ACTIVE_DEVICE_MASK0_ADDRESS,
             CY_USB_DWORD_GET_BYTE0(CY_FPGA_ACTIVE_DEVICE_MASK),
             FPGA_I2C_ADDRESS_WIDTH, true );
    ASSERT_NON_BLOCK(status == CY_SCB_I2C_SUCCESS,  status);
    /*Enable device 8 - 14 */
    status = Cy_I2C_Write_Byte(FPGASLAVE_ADDR, FPGA_ACTIVE_DEVICE_MASK1_ADDRESS,
             CY_USB_DWORD_GET_BYTE1(CY_FPGA_ACTIVE_DEVICE_MASK),
             FPGA_I2C_ADDRESS_WIDTH, true );
    ASSERT_NON_BLOCK(status == CY_SCB_I2C_SUCCESS,  status);
    /*Enable device 16 - 23*/
    status = Cy_I2C_Write_Byte(FPGASLAVE_ADDR, FPGA_ACTIVE_DEVICE_MASK2_ADDRESS,
             CY_USB_DWORD_GET_BYTE2(CY_FPGA_ACTIVE_DEVICE_MASK),
             FPGA_I2C_ADDRESS_WIDTH, true );
    ASSERT_NON_BLOCK(status == CY_SCB_I2C_SUCCESS,  status);
    /*Enable device 30 - 24*/
    status = Cy_I2C_Write_Byte(FPGASLAVE_ADDR, FPGA_ACTIVE_DEVICE_MASK3_ADDRESS,
             CY_USB_DWORD_GET_BYTE3(CY_FPGA_ACTIVE_DEVICE_MASK),
             FPGA_I2C_ADDRESS_WIDTH, true );
    ASSERT_NON_BLOCK(status == CY_SCB_I2C_SUCCESS,  status);

    /*Devices from 0 -> 14  = Send data to FX,
     *Devices from 16 -> 30 = Receive data from FX */
    for(uint8_t devIndex = 0; devIndex < CY_FPGA_MAX_DEVICE_NUM; devIndex++)
    {
        if((1 << devIndex) & CY_FPGA_ACTIVE_DEVICE_MASK)
        {
            Cy_App_ConfigFpgaDeviceInstance(pAppCtxt, devIndex, (devIndex > 14)? SL_OUT_ENABLED:SL_OUT_DISABLED);
        }
    }
}



