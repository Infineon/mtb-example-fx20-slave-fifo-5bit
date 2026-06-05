/***************************************************************************//**
* \file cy_fpga.h
* \version 1.0
*
* Provided API declarations for the FPGA configuration support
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
***************************************************************************/



#ifndef _FPGA_H_
#define _FPGA_H_

#include "cy_usb_app.h"
#include "cy_app_utils.h"

#if defined(__cplusplus)
extern "C" {
#endif

#define ENABLE_FPGA_CONFIG                      (0)


/*FPGA configuration pins*/
#define FPGA_CDONE_PIN                          (P4_4_PIN)
#define FPGA_CDONE_PORT                         (P4_4_PORT)

#define FPGA_CRESET_PORT                        (P4_3_PORT)
#define FPGA_CRESET_PIN                         (P4_3_PIN)

#define FPGA_CSI_PORT                            (P6_4_PORT)
#define FPGA_CSI_PIN                             (P6_4_PIN)

#define FPGA_SSN_PORT                             (P6_3_PORT)
#define FPGA_SSN_PIN                              (P6_3_PIN)

#define FPGA_SOFTRESET_PORT                       (P11_5_PORT)
#define FPGA_SOFTRESET_PIN                        (P11_5_PIN)

/* Set to 1 when only FPGA binary is present.
   Set to 0 when both FPGA binary and SoC file is present.
   This is so to give control to FX to hold FPGA in config mode before the 
   RISC-V core boot starts */
#define CONFIG_CDONE_AS_INPUT (1)


#define FPGA_ADDRESS_OFFSET                     (0)
#define DUMMY_CYCLE                             (150)

#define MAX_DUMMY_CYCLES_COUNT                  (8192)
#define EFINIX_MAX_CONFIG_FILE_SIZE             (6262080)

typedef enum cy_en_fpgaConfigMode_t
{
    ACTIVE_SERIAL_MODE,
    PASSIVE_SERIAL_x4_MODE,
    PASSIVE_SERIAL_x8_MODE
}cy_en_fpgaConfigMode_t;

/* EZ-USB FX Control Center application appends a metadata section to any file it programs to the external flash.
 * This can be used by the application using the flash to find out details such as start address, size etc. about the programmed file */

typedef struct 
{
    uint32_t startSignature;
    uint32_t fpgaFileStartAddress;
    uint32_t fpgaFileSize;
    uint32_t reserved1;
    uint32_t reserved2;
    uint32_t endSignature;
}cy_stc_externalFlashMetadata_t;


#define CY_APP_QSPI_METADATA_ADDRESS            (0x00)
#define CY_APP_QSPI_METADATA_SIZE               (24)
#define CY_APP_QSPI_METADATA_SIGNATURE          (0x23584649) /*IFX#*/
#define CY_FPGA_MAX_CONFIG_WAIT                 (5000)       /*5 seconds*/

bool Cy_FPGA_StartConfiguration(cy_stc_usb_app_ctxt_t *pAppCtxt, 
                                cy_en_fpgaConfigMode_t mode);

bool Cy_FPGA_InitConfigInterface(cy_stc_usb_app_ctxt_t *pAppCtxt,
        cy_en_fpgaConfigMode_t mode);

void Cy_App_SetDeviceStreamCtrl(cy_stc_usb_app_ctxt_t *pAppCtxt, 
                                uint8_t deviceIndex, bool enable);

void Cy_FPGA_WaitForConfiguration(cy_stc_usb_app_ctxt_t *pAppCtxt);

#if defined(__cplusplus)
}
#endif


#endif /*_FPGA_H_*/

