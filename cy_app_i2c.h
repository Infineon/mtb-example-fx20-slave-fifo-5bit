/***************************************************************************//**
* \file cy_usb_i2c.h
* \version 1.0
*
* Defines I2C related macros and functions
*
*******************************************************************************
* \copyright
* (c) (2021-2024), Cypress Semiconductor Corporation (an Infineon company) or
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

#ifndef _CY_USB_I2C_H_
#define _CY_USB_I2C_H_

#include "cy_usb_app.h"

#if defined(__cplusplus)
extern "C" {
#endif

#define FPGASLAVE_ADDR                (0x0D)        //FPGA i2c address (Do not change)

/* I2C Related macro */
#define I2C_READ                       (1)
#define I2C_WRITE                      (0)
#define FPGA_I2C_ADDRESS_WIDTH         (2)
#define FPGA_I2C_DATA_WIDTH            (1)
#define I2C_BUFF_SIZE                  (10)
#define I2C_DATARATE                   (100000)
#define I2C_INCLK_TARGET_FREQ          (3200000)

extern cy_stc_scb_i2c_context_t I2C_context;


typedef enum cy_en_fpgaRegMap_t
{
    /*Common Register Info*/
    FPGA_MAJOR_VERSION_ADDRESS             = 0x00,
    FPGA_MINOR_VERSION_ADDRESS             = 0x00,

    FPGA_ACTIVE_DEVICE_MASK0_ADDRESS  = 0x08,
    FPGA_ACTIVE_DEVICE_MASK1_ADDRESS  = 0x09,
    FPGA_ACTIVE_DEVICE_MASK2_ADDRESS  = 0x0A,
    FPGA_ACTIVE_DEVICE_MASK3_ADDRESS  = 0x0B,

    /*Device related Info*/
    DEVICE0_OFFSET                         = 0x10,
        DEVICE_ADDRESS_OFFSET                  = 0x07,

    FPGA_DEVICE_STREAM_ENABLE_ADDRESS      = 0x00,
        STREAM_DISABLE                     = 0x00,
        STREAM_ENABLE                      = 0x02,
        SLFIFO_OUT_ENABLE                      = 0x80,

    FPGA_DEVICE_THREAD_INFO                    = 0x03,
    FPGA_DEVICE_SOCKET_INFO                    = 0x04,
    FPGA_DEVICE_BUFFER_SIZE_LSB                = 0x05,
    FPGA_DEVICE_BUFFER_SIZE_MSB                = 0x06,
} cy_en_fpgaRegMap_t;


#define CY_FPGA_ACTIVE_DEVICE_MASK              (0x7FFF7FFF) /* Enable device 0 - 14, 16 - 30 */
#define GET_TX_DEVICE_NUM_FROM_EP(epnum)        (epnum + 15) /*OUT EP 1 is mapped to TX device 16 and so on.*/
#define SL_OUT_ENABLED  (1)
#define SL_OUT_DISABLED (0)
#define CY_FPGA_MAX_DEVICE_NUM (32)

/*****************************************************************************
* Function Name: Cy_USB_I2CInit(void)
******************************************************************************
* Summary:
* I2C Master Init function
*
* Parameters:
*  void
*
* Return:
*  Does not return.
*****************************************************************************/
void Cy_USB_I2CInit (void);

/*****************************************************************************
* Function Name: Cy_I2C_MasterEvent(uint32_t events)
******************************************************************************
* Summary:
*  I2C master event callback function, handling various i2c master event
*
* Parameters:
* \param events
*  i2c master events
*
* Return:
*  Does not return.
*****************************************************************************/
void Cy_I2C_MasterEvent(uint32_t events);

/*****************************************************************************
* Function Name: Cy_I2C_Read(uint16_t slaveAddress,uint16_t registerAddress,
                    uint8_t *data,
                    uint8_t addressWidth,
                    uint8_t dataWidth)
******************************************************************************
* Summary:
*  Function to read data from i2c slave
*
* Parameters:
* \param slaveAddress
* 7-bit i2c slave address
* \param registerAddress
* i2c slave register address
* \param data
* pointer to data receive buffer
* \param addressWidth
* address size (in bytes)
* \param dataWidth
* data size (in bytes)
*
* Return:
*  0 for read success, error code for unsuccess.
*****************************************************************************/
cy_en_scb_i2c_status_t Cy_I2C_Read (uint16_t slaveAddress,uint16_t registerAddress, uint8_t *data, uint8_t addressWidth, uint8_t dataWidth);

/*****************************************************************************
* Function Name: Cy_I2C_Write(uint16_t slaveAddress,uint16_t registerAddress,
                    uint8_t data,
                    uint8_t addressWidth,
                    uint8_t dataWidth)
******************************************************************************
* Summary:
* Function to write data to i2c slave 
*
* Parameters:
* \param slaveAddress
* 7-bit i2c slave address
* \param registerAddress
* i2c slave register address
* \param data
* pointer to data buffer
* \param addressWidth
* address size (in bytes)
* \param dataWidth
* data size (in bytes)
*
* Return:
*  0 for read success, error code for unsuccess.
*****************************************************************************/
cy_en_scb_i2c_status_t Cy_I2C_Write (uint16_t slaveAddress,uint16_t registerAddress, uint8_t data, uint8_t addressWidth, uint8_t dataWidth,
bool verbose);

/*****************************************************************************
* Function Name: Cy_FPGAGetVersion(cy_stc_usb_app_ctxt_t *pAppCtx)
******************************************************************************
* Summary:
*  Function to read FPGA version
*
* Parameters:
*  \param pAppCtxt
* application layer context pointer
*
* Return:
* i2c status
*****************************************************************************/
cy_en_scb_i2c_status_t Cy_FPGAGetVersion(cy_stc_usb_app_ctxt_t *pAppCtxt);


/*****************************************************************************
* Function Name: Cy_App_ConfigFpgaRegisters
******************************************************************************
* \brief:
*  Function to configure FPGA registers
*
* Parameters:
*  \param pAppCtxt
* application layer context pointer
*
* Return:
* void
*****************************************************************************/
void Cy_App_ConfigFpgaRegisters(cy_stc_usb_app_ctxt_t *pAppCtxt);

/*****************************************************************************
* Function Name: Cy_USB_I2CInit
******************************************************************************
* Summary:
*  Function to initialize I2C
*
* Parameters:
*  void
*
* Return:
* void
*****************************************************************************/
void Cy_USB_I2CInit (void);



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
void Cy_App_UpdateDmaBufferSizeRegister(cy_stc_usb_app_ctxt_t *pAppCtxt, uint8_t devIndex, uint32_t bufferSize);

#if defined(__cplusplus)
}
#endif

#endif //End _CY_USB_I2C_H_
