/***************************************************************************//**
* \file cy_fpga.c
* \version 1.0
*
*  Adds support for FPGA configuration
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


#include "cy_fpga.h"
#include "cy_app_utils.h"
#include "cy_usb_qspi.h"


cy_en_fpgaConfigMode_t glFpgaConfigMode = PASSIVE_SERIAL_x4_MODE;
cy_stc_externalFlashMetadata_t glFpgaFileMetadata;

/*****************************************************************************
 * Function Name: Cy_FPGA_InitConfigPins
 *****************************************************************************
 * Summary:
 *  Initialize FPGA configuration pins based on selected configuration mode
 *
 * Parameters:
 *  \param pAppCtxt
 *  Application context pointer
 *  \param mode
 *  FPGA configuration mode (Active Serial, Passive Serial x4/x8)
 *
 * Return:
 *  void
 ****************************************************************************/
static void Cy_FPGA_InitConfigPins(cy_stc_usb_app_ctxt_t *pAppCtxt, 
                                   cy_en_fpgaConfigMode_t mode)
{
    cy_en_gpio_status_t status = CY_GPIO_SUCCESS;
    cy_stc_gpio_pin_config_t pinCfg;
    memset((void *)&pinCfg, 0, sizeof(pinCfg));

    /* Configure output GPIOs. */
    pinCfg.driveMode = CY_GPIO_DM_STRONG_IN_OFF;
    pinCfg.hsiom = HSIOM_SEL_GPIO;

    status = Cy_GPIO_Pin_Init (FPGA_CRESET_PORT, FPGA_CRESET_PIN, &pinCfg);
    ASSERT_NON_BLOCK(status == CY_GPIO_SUCCESS, status);

    Cy_GPIO_Clr (FPGA_CRESET_PORT, FPGA_CRESET_PIN);

    status = Cy_GPIO_Pin_Init(FPGA_SSN_PORT, FPGA_SSN_PIN, &pinCfg);
    ASSERT_NON_BLOCK(status == CY_GPIO_SUCCESS, status);

    if(mode == ACTIVE_SERIAL_MODE)
    {
        /*FPGA's SSL_N should be HIGH for Active Serial*/
        Cy_GPIO_Set(FPGA_SSN_PORT, FPGA_SSN_PIN);
    }
    else
    {
        Cy_GPIO_Clr(FPGA_SSN_PORT, FPGA_SSN_PIN);
    }

    status = Cy_GPIO_Pin_Init(FPGA_CSI_PORT, FPGA_CSI_PIN, &pinCfg);
    ASSERT_NON_BLOCK(status == CY_GPIO_SUCCESS, status);

    /* PROGRAM# is connected to CSI pin of FPGA. CSI pin should be always HIGH */
    Cy_GPIO_Set(FPGA_CSI_PORT, FPGA_CSI_PIN);

    status = Cy_GPIO_Pin_Init(FPGA_SOFTRESET_PORT, FPGA_SOFTRESET_PIN, &pinCfg);
    ASSERT_NON_BLOCK(status == CY_GPIO_SUCCESS, status);

    Cy_GPIO_Set (FPGA_SOFTRESET_PORT, FPGA_SOFTRESET_PIN);

#if CONFIG_CDONE_AS_INPUT
    /* Configure input GPIO. */
    pinCfg.driveMode = CY_GPIO_DM_HIGHZ;
    pinCfg.hsiom = HSIOM_SEL_GPIO;
    status = Cy_GPIO_Pin_Init (FPGA_CDONE_PORT, FPGA_CDONE_PIN, &pinCfg);
#else
    status = Cy_GPIO_Pin_Init (FPGA_CDONE_PORT, FPGA_CDONE_PIN, &pinCfg);
    Cy_GPIO_Clr (FPGA_CDONE_PORT, FPGA_CDONE_PIN);
#endif
    ASSERT_NON_BLOCK(status == CY_GPIO_SUCCESS, status);
}

static bool Cy_FPGA_WaitForCDone(uint32_t timeoutMs)
{
    bool cdoneVal = false;
    uint32_t maxWait = timeoutMs;

    while (cdoneVal == false)
    {
        /*Check if CDONE is HIGH or FPGA is configured */
        cdoneVal = Cy_GPIO_Read(FPGA_CDONE_PORT, FPGA_CDONE_PIN);
        Cy_SysLib_Delay(1);
        maxWait--;
        if (!maxWait)
        {
            break;
        }
    }
    if((maxWait == 0) && (cdoneVal == false))
    {
        LOG_ERROR("FPGA not configured \r\n");
        return false;
    }
    else
    {
        DBG_APP_INFO("FPGA is configured \r\n");
    }
    return true;
}


/*****************************************************************************
 * Function Name: Cy_FPGA_WaitForConfiguration
 *****************************************************************************
 * \brief
 *  Wait for FPGA configuration completion and handle reset sequence
 *
 * Parameters:
 *  \param pAppCtxt
 *  Application context pointer
 *
 * Return:
 *  void
 *****************************************************************************/
void Cy_FPGA_WaitForConfiguration(cy_stc_usb_app_ctxt_t *pAppCtxt)
{
    cy_en_gpio_status_t status = CY_GPIO_SUCCESS;
    cy_stc_gpio_pin_config_t pinCfg;
    memset((void *)&pinCfg, 0, sizeof(pinCfg));

    /* Configure output GPIOs. */
    pinCfg.driveMode = CY_GPIO_DM_STRONG_IN_OFF;
    pinCfg.hsiom = HSIOM_SEL_GPIO;

    status = Cy_GPIO_Pin_Init (FPGA_CRESET_PORT, FPGA_CRESET_PIN, &pinCfg);
    ASSERT_NON_BLOCK(status == CY_GPIO_SUCCESS, status);

    Cy_GPIO_Set (FPGA_CRESET_PORT, FPGA_CRESET_PIN);

    /* Configure input GPIO. */
    pinCfg.driveMode = CY_GPIO_DM_HIGHZ;
    pinCfg.hsiom = HSIOM_SEL_GPIO;
    status = Cy_GPIO_Pin_Init (FPGA_CDONE_PORT, FPGA_CDONE_PIN, &pinCfg);
    ASSERT_NON_BLOCK(status == CY_GPIO_SUCCESS, status);

    if (Cy_FPGA_WaitForCDone(CY_FPGA_MAX_CONFIG_WAIT) == false)
    {
        LOG_ERROR("FPGA Configuration Failed! \n\r");
    }
    else
    {
        LOG_COLOR("FPGA Configuration Done \n\r");
    }
}

/*****************************************************************************
 * Function Name: Cy_FPGA_StartConfiguration
 *****************************************************************************
 * \brief
 *  Start FPGA configuration process using Active Serial or Passive Serial mode
 *
 * Parameters:
 *  \param pAppCtxt
 *  Application context pointer
 *  \param mode
 *  FPGA configuration mode (Active Serial, Passive Serial x4/x8)
 *
 * Return:
 *  bool - true if FPGA configuration successful, false otherwise
 *****************************************************************************/
bool Cy_FPGA_StartConfiguration(cy_stc_usb_app_ctxt_t *pAppCtxt, cy_en_fpgaConfigMode_t mode)
{
    bool isFPGAConfigured = false;
    uint32_t cdoneVal = 0;
    uint32_t maxWait = 1000;
    cy_en_smif_slave_select_t configSlaveSel = CY_SMIF_SLAVE_SELECT_0;
    cy_en_flash_index_t flashMode = SPI_FLASH_0;

    /*  In Active Mode of configuration FX device sets up the pins as defined by Efinix, release control of the SPI pins
        and release the bus for FPGA to configure itself
     */
    if(mode == ACTIVE_SERIAL_MODE)
    {
        Cy_QSPI_ConfigureSMIFPins(false);

        DBG_APP_INFO("Starting Active Serial FPGA Configuration\r\n");

        Cy_GPIO_Set(FPGA_CRESET_PORT, FPGA_CRESET_PIN);

        Cy_SysLib_Delay(2000);

        cdoneVal = false;
        while (cdoneVal == false)
        {
            /*Check if CDONE is LOW*/
            cdoneVal = Cy_GPIO_Read(FPGA_CDONE_PORT, FPGA_CDONE_PIN);
            Cy_SysLib_Delay(1);
            maxWait--;
            if (!maxWait)
            {
                break;
            }
        }

        if (cdoneVal)
        {
            isFPGAConfigured = true;
            LOG_COLOR("FPGA Configuration Done \n\r");
        }
        else
        {
            /*Keep the FPGA in reset if the config fails. This is to prevent the FPGA
             *from taking control of the SPI lines which prevents FX10's access to QSPI Flash */
            Cy_GPIO_Clr(FPGA_CRESET_PORT, FPGA_CRESET_PIN);
            LOG_COLOR("FPGA Configuration Failed! \n\r");
        }

        /*Re-init SMIF pins. This should not affect the RISC-V boot
         *also as there is sufficient delay of 2 seconds*/
        Cy_QSPI_ConfigureSMIFPins(true);
    }
    else
    {
        if(mode == PASSIVE_SERIAL_x4_MODE)
        {
            configSlaveSel = CY_SMIF_SLAVE_SELECT_0;
            flashMode = SPI_FLASH_0;
        }
        else if(mode == PASSIVE_SERIAL_x8_MODE)
        {
            configSlaveSel = (cy_en_smif_slave_select_t)(CY_SMIF_SLAVE_SELECT_0 | CY_SMIF_SLAVE_SELECT_1);
            flashMode = DUAL_SPI_FLASH;
        }

#if CONFIG_CDONE_AS_INPUT
        uint32_t bitFileSize = EFINIX_MAX_CONFIG_FILE_SIZE;
#else
        uint32_t bitFileSize = EFINIX_FPGA_SOC_MERGED_FILE_SIZE;
#endif
        
        uint32_t bitFileStartAddress = 0;
        cy_en_smif_status_t status = CY_SMIF_SUCCESS;

        uint8_t addrArray[3];

        Cy_QSPI_Read(CY_APP_QSPI_METADATA_ADDRESS, (uint8_t *)&glFpgaFileMetadata,
        CY_APP_QSPI_METADATA_SIZE, flashMode);
        
        /*  
            This project expects the FPGA binary to be programmed through EZ-USB FX Control Center.
            This tool prepends a metadata to the FPGA binary during programming.
            This metadata will be used for getting details such as FPGA file size and start address.
        */
        if(glFpgaFileMetadata.startSignature == CY_APP_QSPI_METADATA_SIGNATURE)
        {
            LOG_COLOR("Metadata details: FPGA File Size:0x%x FPGA File Start:0x%x\r\n",
                    glFpgaFileMetadata.fpgaFileSize,
                    glFpgaFileMetadata.fpgaFileStartAddress);
            bitFileStartAddress = glFpgaFileMetadata.fpgaFileStartAddress;
            bitFileSize = glFpgaFileMetadata.fpgaFileSize;
        }
        else
        {
            bitFileStartAddress = 0x00;
            LOG_ERROR("FPGA Config metadata not detected. Check if the FPGA binary is programmed using EZ-USB FX control center."
                               "Using default FPGA file start address 0x%x\r\n",
                                bitFileStartAddress);
        }

        Cy_SPI_AddressToArray(bitFileStartAddress, addrArray, CY_APP_QSPI_NUM_ADDRESS_BYTES);

        Cy_GPIO_Clr(FPGA_CRESET_PORT, FPGA_CRESET_PIN);

        Cy_SysLib_Delay(2);

#if CONFIG_CDONE_AS_INPUT
        cdoneVal = true;
        maxWait = 1000;
        while (cdoneVal == true)
        {
            /*Check if CDONE is LOW*/
            cdoneVal = Cy_GPIO_Read(FPGA_CDONE_PORT, FPGA_CDONE_PIN);
            Cy_SysLib_Delay(1);
            maxWait--;
            if (!maxWait)
            {
                break;
            }
        }
#else
        Cy_GPIO_Clr(FPGA_CDONE_PORT, FPGA_CDONE_PIN);
#endif
    
        status = Cy_SMIF_TransmitCommand(SMIF0,
                                CY_APP_QSPI_QREAD_CMD,
                                CY_SMIF_WIDTH_SINGLE,
                                addrArray,
                                CY_APP_QSPI_NUM_ADDRESS_BYTES,
                                CY_SMIF_WIDTH_QUAD,
                                configSlaveSel,
                                CY_SMIF_TX_NOT_LAST_BYTE,
                                &qspiContext);
        ASSERT_NON_BLOCK(status == CY_SMIF_SUCCESS, status);

        status = Cy_SMIF_TransmitCommand(SMIF0,
                                CY_APP_QSPI_QREAD_MODE_CMD,
                                CY_SMIF_WIDTH_QUAD,
                                NULL,
                                CY_SMIF_CMD_WITHOUT_PARAM,
                                CY_SMIF_WIDTH_NA,
                                configSlaveSel,
                                CY_SMIF_TX_NOT_LAST_BYTE,
                                &qspiContext);
        ASSERT_NON_BLOCK(status == CY_SMIF_SUCCESS, status);

        status = Cy_SMIF_SendDummyCycles(SMIF0, CY_APP_QSPI_QREAD_NUM_DUMMY_CYCLES_SFL);
        ASSERT_NON_BLOCK(status == CY_SMIF_SUCCESS, status);


        Cy_GPIO_Set(FPGA_CRESET_PORT, FPGA_CRESET_PIN);

        Cy_SysLib_Delay(6); /*Minimum time between deassertion of CRESET_N to first valid configuration data.*/

        /* Passive x4 - One clock cycle shifts out 4 bits. Two clock cycles => 1
         * byte. For X bytes, X *2 clock cycles are required */
        uint32_t cycles = MAX_DUMMY_CYCLES_COUNT;
        uint32_t remainingCycles = (mode == PASSIVE_SERIAL_x4_MODE)? bitFileSize*2 : bitFileSize;
                
        /* Extra clocks to get the FPGA into user mode */
        remainingCycles += DUMMY_CYCLE;
       

        while (remainingCycles > 0)
        {
            cycles = CY_USB_MIN(remainingCycles, MAX_DUMMY_CYCLES_COUNT);
            if (Cy_SMIF_GetCmdFifoStatus(SMIF0) < 3)
            {
                status = Cy_SMIF_SendDummyCycles(SMIF0, cycles);
                ASSERT_NON_BLOCK(status == CY_SMIF_SUCCESS, status);
                remainingCycles -= cycles;
            }
        }
       

#if CONFIG_CDONE_AS_INPUT
        cdoneVal = false;
        maxWait = 1000;
        while (cdoneVal == false)
        {
            /* Check if CDONE is LOW */
            cdoneVal = Cy_GPIO_Read(FPGA_CDONE_PORT, FPGA_CDONE_PIN);
            Cy_SysLib_Delay(1);
            maxWait--;
            if (!maxWait)
            {
                break;
            }
        }
#else
        cy_stc_gpio_pin_config_t pinCfg;
        memset((void *)&pinCfg, 0, sizeof(pinCfg));
        pinCfg.driveMode = CY_GPIO_DM_HIGHZ;
        pinCfg.hsiom = HSIOM_SEL_GPIO;

        Cy_QSPI_ConfigureSMIFPins(false);

        Cy_GPIO_Pin_Init(FPGA_CDONE_PORT, FPGA_CDONE_PIN, &pinCfg);
#endif

        maxWait = 1000;
        cdoneVal = false;
        while (cdoneVal == false)
        { 
            /* Check if CDONE is LOW */
            cdoneVal = Cy_GPIO_Read(FPGA_CDONE_PORT, FPGA_CDONE_PIN);
            Cy_SysLib_Delay(1);
            maxWait--;
            if (!maxWait)
            {
                break;
            }
        }


        if (cdoneVal)
        {
            isFPGAConfigured = true;
            LOG_COLOR("FPGA Configuration done!\r\n");
            Cy_GPIO_Clr(FPGA_SOFTRESET_PORT,FPGA_SOFTRESET_PIN);
            Cy_SysLib_Delay(10);
            Cy_GPIO_Set(FPGA_SOFTRESET_PORT,FPGA_SOFTRESET_PIN);
            DBG_APP_TRACE("FPGA Soft Reset Done\r\n");
        }
        else
        {
            LOG_ERROR("FPGA Configuration Failed \n\r");
        }

#if (!CONFIG_CDONE_AS_INPUT)
        DELAY_MILLI(3000);
        /*Re-init SMIF pins. This should not affect the RISC-V boot
         *also as there is sufficient delay of 3 seconds and SOC SPI activity was seen for <2 secs*/
        Cy_QSPI_ConfigureSMIFPins(true);
#endif
    }
    return isFPGAConfigured;
}

/*****************************************************************************
 * Function Name: Cy_FPGA_InitConfigInterface
 *****************************************************************************
 * Summary:
 *  Initialize FPGA configuration interface including SMIF, flash, and GPIO pins
 *
 * Parameters:
 *  \param pAppCtxt
 *  Application context pointer
 *  \param configMode
 *  FPGA configuration mode (Passive Serial x4/x8)
 *
 * Return:
 *  bool - true if initialization successful, false otherwise
 ****************************************************************************/
bool Cy_FPGA_InitConfigInterface(cy_stc_usb_app_ctxt_t *pAppCtxt,
        cy_en_fpgaConfigMode_t configMode)
{
    cy_en_smif_status_t status = CY_SMIF_SUCCESS;
    cy_en_flashMode_t flashMode = QUAD_MODE;

    /*SMIF*/
    status = Cy_SMIF_Start(pAppCtxt);
    ASSERT_NON_BLOCK(status == CY_SMIF_SUCCESS, status);

    /*Flash memories*/
    if(configMode == PASSIVE_SERIAL_x4_MODE)
    {
        flashMode = QUAD_MODE;
    }
    else if(configMode == PASSIVE_SERIAL_x8_MODE)
    {
        flashMode = OCTAL_MODE;
    }

    status = Cy_SPI_FlashInit(SPI_FLASH_0, flashMode);
    ASSERT_NON_BLOCK(status == CY_SMIF_SUCCESS, status);

    /*FPGA Config interface pins*/
    Cy_FPGA_InitConfigPins(pAppCtxt, configMode);

    if(CY_SMIF_SUCCESS == status )
    {
        return true;
    }
    else
    {
        return false;
    }
}

