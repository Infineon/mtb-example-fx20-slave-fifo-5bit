# EZ-USB&trade; FX20: 5-bit synchronous slave FIFO application

This code example demonstrates how to transfer data between LVCMOS and USB using a 5-bit slave FIFO interface on Infineon's EZ-USB&trade; FX20 device. It shows how to configure and use the sensor interface port (SIP) to receive multiple data streams and forward them to separate USB endpoints.

> **Note:** This example also works with EZ-USB&trade; FX10, FX5N, and FX5 devices.

The 5-bit slave FIFO protocol allows dynamic mapping of GPIF threads to USB endpoints using five address lines and the `EPSWITCH#` signal. This enables flexible socket selection beyond the four endpoints supported by the 2-bit slave FIFO.

A master device (e.g., FPGA) implementing Infineon's synchronous slave FIFO 5-bit protocol is required for data transfers for testing this code example. The code example provides precompiled FPGA binary in the *Bitfile* folder.

Key protocol features:

- USB 3.2 Gen1/Gen2 and USB 2.0 (no Full-Speed support)
- Data loopback between USB to LVCMOS (USB OUT data is read by the FPGA through the LVCMOS TX sockets and sent back to the LVCMOS RX sockets. This is sent to USB-IN endpoints)
- Supports only LVCMOS WideLink mode
- Serial communication block (SCB0) is used in I2C master mode to configure and to enable or disable the data stream from the FPGA
- Debug logs from the application are output using either the Full-Speed USB debug port (J3) or SCB1 in UART mode

[View this README on GitHub.](https://github.com/Infineon/mtb-example-fx20-slave-fifo-5bit)

[Provide feedback on this code example.](https://yourvoice.infineon.com/jfe/form/SV_1NTns53sK2yiljn?Q_EED=eyJVbmlxdWUgRG9jIElkIjoiQ0UyNDEzNTkiLCJTcGVjIE51bWJlciI6IjAwMi00MTM1OSIsIkRvYyBUaXRsZSI6IkVaLVVTQiZ0cmFkZTsgRlgyMDogNS1iaXQgc3luY2hyb25vdXMgc2xhdmUgRklGTyBhcHBsaWNhdGlvbiIsInJpZCI6InN1bWl0Lmt1bWFyQGluZmluZW9uLmNvbSIsIkRvYyB2ZXJzaW9uIjoiMS4wLjEiLCJEb2MgTGFuZ3VhZ2UiOiJFbmdsaXNoIiwiRG9jIERpdmlzaW9uIjoiTUNEIiwiRG9jIEJVIjoiV0lSRUQiLCJEb2MgRmFtaWx5IjoiU1NfVVNCIn0=)


## Requirements

- [ModusToolbox&trade;](https://www.infineon.com/modustoolbox) v3.5 or later (tested with v3.5)
- Board support package (BSP) minimum required version: 4.3.3
- Programming language: C


## Supported toolchains (make variable 'TOOLCHAIN')

- GNU Arm&reg; Embedded Compiler v11.3.1 (`GCC_ARM`) – Default value of `TOOLCHAIN`
- Arm&reg; Compiler v6.22 (`ARM`)


## Supported kits (make variable 'TARGET')

- [EZ-USB&trade; FX20 DVK](https://www.infineon.com/fx20) (`KIT_FX20_FMC_001`) – Default value of `TARGET`


## Hardware setup

This example uses the board's default configuration. See the kit user guide to ensure that the board is configured correctly.

The example uses the [Titanium Ti180 J484 Development Kit](https://www.efinixinc.com/products-devkits-titaniumti180j484.html) to drive the LVCMOS interface on the FX20 device based on the synchronous slave FIFO protocol. While running the application, connect the FMC connector (J8) on the FX20 DVK to the FMC connector on the J484 board.


## Software setup

See the [ModusToolbox&trade; tools package installation guide](https://www.infineon.com/ModusToolboxInstallguide) for information about installing and configuring the tools package.

Install a terminal emulator if you do not have one. Instructions in this document use [Tera Term](https://teratermproject.github.io/index-en.html).

Install the [EZ-USB&trade; FX Control Center](https://softwaretools.infineon.com/tools/com.ifx.tb.tool.ezusbfxcontrolcenter) application for assistance with device programming and testing.

Install the [Efinity Software](https://www.efinixinc.com/products-efinity.html) from EFINIX to get the tools to program the Titanium Ti180 J484 Development Kit.


## Using the code example

### Create the project

The ModusToolbox&trade; tools package provides the Project Creator as both a GUI tool and a command line tool.

<details><summary><b>Use Project Creator GUI</b></summary>

1. Open the Project Creator GUI tool

   There are several ways to do this, including launching it from the dashboard or from inside the Eclipse IDE. For more details, see the [Project Creator user guide](https://www.infineon.com/ModusToolboxProjectCreator) (locally available at *{ModusToolbox&trade; install directory}/tools_{version}/project-creator/docs/project-creator.pdf*)

2. On the **Choose Board Support Package (BSP)** page, select a kit supported by this code example. See [Supported kits](#supported-kits-make-variable-target)

   > **Note:** To use this code example for a kit not listed here, you may need to update the source files. If the kit does not have the required resources, the application may not work

3. On the **Select Application** page:

   a. Select the **Applications(s) Root Path** and the **Target IDE**

      > **Note:** Depending on how you open the Project Creator tool, these fields may be pre-selected for you

   b. Select this code example from the list by enabling its check box

      > **Note:** You can narrow the list of displayed examples by typing in the filter box

   c. (Optional) Change the suggested **New Application Name** and **New BSP Name**

   d. Click **Create** to complete the application creation process

</details>


<details><summary><b>Use Project Creator CLI</b></summary>

The 'project-creator-cli' tool can be used to create applications from a CLI terminal or from within batch files or shell scripts. This tool is available in the *{ModusToolbox&trade; install directory}/tools_{version}/project-creator/* directory.

Use a CLI terminal to invoke the 'project-creator-cli' tool. On Windows, use the command-line 'modus-shell' program provided in the ModusToolbox&trade; installation instead of a standard Windows command-line application. This shell provides access to all ModusToolbox&trade; tools. You can access it by typing "modus-shell" in the search box in the Windows menu. In Linux and macOS, you can use any terminal application.

The following example clones the "[mtb-example-fx20-slave-fifo-5bit](https://github.com/Infineon/mtb-example-fx20-slave-fifo-5bit)" application with the desired name "Slave_FIFO_5Bit" configured for the *KIT_FX20_FMC_001* BSP into the specified working directory, *C:/mtb_projects*:

   ```
   project-creator-cli --board-id KIT_FX20_FMC_001 --app-id mtb-example-fx20-slave-fifo-5bit --user-app-name Slave_FIFO_5Bit --target-dir "C:/mtb_projects"
   ```

The 'project-creator-cli' tool has the following arguments:

Argument | Description | Required/optional
---------|-------------|-----------
`--board-id` | Defined in the <id> field of the [BSP](https://github.com/Infineon?q=bsp-manifest&type=&language=&sort=) manifest | Required
`--app-id`   | Defined in the <id> field of the [CE](https://github.com/Infineon?q=ce-manifest&type=&language=&sort=) manifest | Required
`--target-dir`| Specify the directory in which the application is to be created if you prefer not to use the default current working directory | Optional
`--user-app-name`| Specify the name of the application if you prefer to have a name other than the example's default name | Optional

<br>

> **Note:** The project-creator-cli tool uses the `git clone` and `make getlibs` commands to fetch the repository and import the required libraries. For details, see the "Project creator tools" section of the [ModusToolbox&trade; tools package user guide](https://www.infineon.com/ModusToolboxUserGuide) (locally available at {ModusToolbox&trade; install directory}/docs_{version}/mtb_user_guide.pdf).

</details>


### Open the project

After the project has been created, you can open it in your preferred development environment.


<details><summary><b>Eclipse IDE</b></summary>

If you opened the Project Creator tool from the included Eclipse IDE, the project will open in Eclipse automatically.

For more details, see the [Eclipse IDE for ModusToolbox&trade; user guide](https://www.infineon.com/MTBEclipseIDEUserGuide) (locally available at *{ModusToolbox&trade; install directory}/docs_{version}/mt_ide_user_guide.pdf*).

</details>


<details><summary><b>Visual Studio (VS) Code</b></summary>

Launch VS Code manually, and then open the generated *{project-name}.code-workspace* file located in the project directory.

For more details, see the [Visual Studio Code for ModusToolbox&trade; user guide](https://www.infineon.com/MTBVSCodeUserGuide) (locally available at *{ModusToolbox&trade; install directory}/docs_{version}/mt_vscode_user_guide.pdf*).

</details>


<details><summary><b>Command line</b></summary>

If you prefer to use the CLI, open the appropriate terminal, and navigate to the project directory. On Windows, use the command-line 'modus-shell' program; on Linux and macOS, you can use any terminal application. From there, you can run various `make` commands.

For more details, see the [ModusToolbox&trade; tools package user guide](https://www.infineon.com/ModusToolboxUserGuide) (locally available at *{ModusToolbox&trade; install directory}/docs_{version}/mtb_user_guide.pdf*).

</details>


### Using this code example with specific manufacturer part numbers (MPNs)

By default, the code example build is targeted for the CYUSB4024-BZXI MPN, which has 512 KB of flash memory and 1024 KB of buffer RAM. Use the **BSP Assistant** tool to modify the application to target different EZ-USB&trade; FX20, EZ-USB&trade; FX10, EZ-USB&trade; FX5N, or EZ-USB&trade; FX5 family MPNs, as shown in **Table 1**.

> **Note:** This application utilizes the Quad SPI interface on the EZ-USB&trade; FX device and hence is not supported on CYUSB4022-FCAXI, CYUSB4012-FCAXI, CYUSB3282-FCAXI, and CYUSB3082-FCAXI devices.

**Table 1. MPNs supported by this code example**

Part Number       | Family | Flash size (KB) | Buffer RAM size (KB)
:---------------- | :----- | :-------------- | :-------------------
CYUSB4024-BZXI    | FX20   | 512             | 1024
CYUSB4014-FCAXI   | FX10   | 512             | 1024
CYUSB4013-FCAXI   | FX10   | 512             | 1024
CYUSB3284-FCAXI   | FX5N   | 512             | 1024
CYUSB3084-FCAXI   | FX5    | 512             | 1024
CYUSB3083-FCAXI   | FX5    | 512             | 1024


#### Setup for a different MPN

Perform the following steps to modify the code example to work on a different MPN, as listed in **Table 1**:

1. Launch the BSP Assistant tool:

   a. **Eclipse IDE:** Launch the BSP Assistant tool by navigating to **Quick Panel** > **Tools**

   b. **Visual Studio Code:** Select the ModusToolbox&trade; extension from the left menu bar and launch the BSP Assistant tool, which is available in the **Application** menu of the **MODUSTOOLBOX TOOLS** section

2. In **BSP Assistant**, select **Devices** from the tree view on the left

3. Choose the desired part from the dropdown menu on the right

4. Click **Save** to close the BSP Assistant tool

5. Build the application and proceed with programming


## Operation

1. Connect the board (J2) to your PC using the provided USB cable

2. Connect the USB FS port (J3) on the board to the PC for debug logs

3. Open a terminal program and select the serial COM port. Set the serial port parameters to 8N1 and 921600 baud

4. Browse the *\<CE Title>/BitFiles/* folder for Ti180 FPGA binary and program the FPGA. For more details, see the [J484 kit user guide](https://www.efinixinc.com/products-devkits-titaniumti180j484.html)

5. After successful programming, switch off the FPGA DVK power, connect the FPGA (Titanium Ti180 J484 Development Kit) DVK to the FMC (J8) connector of the KIT_FX20_FMC_001 board, and switch on the FPGA DVK power

6. Perform these steps to program the board using the EZ-USB&trade; FX Control Center (Alpha) application:

   1. To enter Bootloader mode:

         a. Press and hold the PMODE (SW2) switch

         b. Press and release the RESET (SW3) switch

         c. Release the PMODE switch

   2. Open the EZ-USB&trade; FX Control Center application. Observe the EZ-USB&trade; FX20 device displayed as **EZ-USB&trade; FX Bootloader**

   3. Select the **EZ-USB&trade; FX Bootloader** device in EZ-USB&trade; FX Control Center

   4. Click **Program** > **Internal Flash**

   5. Navigate to the *\<CE Title>/build/APP_KIT_FX20_FMC_001/Release* folder within the CE directory and locate the *.hex* file and program. Confirm if the programming is successful in the log window of EZ-USB&trade; FX Control Center

7. After programming, the application starts automatically. Confirm the following title is displayed on the UART terminal:

   **Figure 1. Terminal output on program startup**

   ![](images/terminal_5bit_sff.png)

8. On EZ-USB&trade; FX Control Center, go to the **Data Loopback** tab and select any endpoint pair (i.e. EP 1 IN and EP 1 OUT). Click on **Start** to start data transfers. Click **Stop** and move to the next endpoint pair if needed and repeat the data transfers

9. Change the number of IN/OUT endpoints implementing loopback function by modifying the value of `CY_USB_NUM_ENDP_CONFIGURED` in *cy_usb_app.h*

   This macro should be set to a value of one plus the number of endpoints to enable. For example, changing the value of `CY_USB_NUM_ENDP_CONFIGURED` to '2' will enable a single endpoint so the data can continuously be streamed for throughput measurement. This is because endpoint 0 is required by default


## Debugging


### Using the Arm&reg; debug port

If you have access to a MiniProg or KitProg3 device, you can debug the example to step through the code.

<details><summary><b>In Eclipse IDE</b></summary>

Use the **\<Application Name> Debug (KitProg3_MiniProg4)** configuration in the **Quick Panel**. For details, see the "Program and debug" section in the [Eclipse IDE for ModusToolbox&trade; user guide](https://www.infineon.com/MTBEclipseIDEUserGuide).

</details>


<details><summary><b>In other IDEs</b></summary>

Follow the instructions in your preferred IDE.

</details>

#### Using Jlink for debug

1. Connect the Jlink debugger to the debug header (J9) on the board. The following connections are required:<br>
JLink VTref - DVK J6.1 (V3P3_1P8)<br>
JLink GND   - DVK J6.2 (GND)<br>
JLink RESET - DVK J6.3 (FX_RST)<br>
JLink SWDCLK/TCK - DVK J6.4<br>
JLink SWDIO/TMS - DVK J6.5<br>

Connect TDO and TDI also for JTAG mode of operation.<br>
JLink TDI   - DVK J14.2<br>
JLink TDO   - DVK J14.1<br>

2. Copy and extract <b> JLinkDevices.zip</b> present in this project directory to ```C:\Users\<username>\AppData\Roaming\SEGGER\```.
This will enable support for EZ-USB FX devices in JLink.

3. Navigate to ```bsps/bsp.mk``` and add the following lines at the end of the file to enable support for JLink
```
BSP_PROGRAM_INTERFACE=JLink
#Change below path based on JLink installation path on your system
MTB_JLINK_DIR=C:\Program Files\SEGGER\JLink_V858
```

4. Click on <b>Generate Launches for <project-name></b> button in the MTB Quick Panel to generate the debug configurations using J-Link

5. Click on the <b>mtb-example-fx20-slave-fifo-5bit Debug (JLink)</b> configuration in the MTB Quick Panel to start debugging

### Log messages

The code example and the EZ-USB&trade; FX20 stack output debug log messages indicate any unexpected conditions and highlight the performed operations.

By default, the USB FS port is enabled for debug logs. To enable debug logs on UART, set the `USBFS_LOGS_ENABLE` compiler flag to '0u' in the *Makefile* file. SCB1 of the EZ-USB&trade; FX20 device is used as UART with a Baud rate of 921600 to send out log messages through the P8.1 pin.

The verbosity of the debug log output can be modified by setting the `DEBUG_LEVEL` macro in the *main.c* file with the values shown in **Table 2**.

**Table 2. Debug values**

Macro value | Description
:--------   | :------------
1u          | Enable only error messages
2u          | Enable error and warning messages
3u          | Enable error, warning, and info messages
4u          | Enable all message types


## Design and implementation

The application implements a 5-bit synchronous slave FIFO protocol using the EZ-USB™ FX20 device with the following key components:

- **LVCMOS interface:** Configured for LVCMOS WideLink mode with 5-bit addressing capability

- **FPGA Integration:** Support for external FPGA configuration and communication via I2C (optional)

- **USB Device:** Vendor-specific device with configurable endpoints (up to 15-OUT and 15-IN)

### USB device configuration

- The device enumerates as a vendor-specific USB device with `CY_USB_NUM_ENDP_CONFIGURED` endpoints (configurable, default: 16)
- Supports both USB 3.2 Super Speed and USB 2.0 High-Speed operations


### LVDS/LVCMOS interface configuration

**Port configuration:**

- WideLink LVCMOS (32-bit) interface
- GPIF Thread 0 and Thread 1 are mapped to Port 0's LVDS/LVCMOS sockets for RX operation (data from FPGA to USB)
- GPIF Thread 2 and Thread 3 are mapped to Port 1's LVDS/LVCMOS sockets for TX operation (data from USB to FPGA)


### Address Bus implementation (5-bit)

The 5-bit addressing scheme enables dynamic thread and socket selection:

**Table 3. 5-bit addressing scheme for dynamic thread and socket selection**

A4 | A0 | Thread | Purpose
:--|:---|:-------|:--------------
0  | 0  | 0      | Thread 0 (RX)
0  | 1  | 1      | Thread 1 (RX)
1  | 0  | 2      | Thread 2 (TX)
1  | 1  | 3      | Thread 3 (TX)

<br>

- **A3, A2, A1:** Used for Socket Selection (enabling access to more sockets for each thread)

- **`EPSWITCH#`:** Each thread has 8 physical sockets. One thread can be mapped to a single socket at a time.

   Because FX implements only four physical threads, when more than four sockets are to be accessed over the Slave FIFO interface, an additional control signal called EPSWITCH# signal is used. This signal is used in the state machine for dynamic thread-socket mapping.

   When the socket address [A3,A2,A1] is presented on the interface, FX device interprets [A4,A0] as the thread number and [A3,A2,A1] as the physical socket for the thread selected using [A4,A0]

For example, when the FPGA needs to access physical socket 7 for thread 0, it should drive the address 0b01110 on the 5-bit address bus, i.e.,
[A4,A0] = [0,0]; and [A3,A2,A1] = [1,1,1].
After the assertion of the EPSWITCH# signal, the physical socket of thread 0 changes to 0x7. Now the data accesses can be performed on thread 0, physical socket 0x7.


### Data flow architecture

1. DMA channels are created to forward data received from USB OUT endpoints (EP) to the LVCMOS TX sockets and to forward data received from LVCMOS RX sockets to USB IN endpoints

2. The data received from USB OUT EP is forwarded to the LVCMOS socket based on buffer availability. The FPGA is notified via I2C that this thread or socket pair ('device') has data available and is ready

3. The FPGA performs a read operation after addressing this 'device' using the 5-bit address bus. The FPGA is programmed internally to send this data back to the LVCMOS RX socket using a write operation

see the following figure for details.

**Figure 2. 5-bit data flow diagram**

![](images/5-bit-data-flow-diagram.png)


### FPGA interface


#### Slave FIFO interface

The code example uses a WideLink synchronous slave FIFO interface with 5-bit FIFO addressing when configured in LVCMOS mode. The slave FIFO interface connections are:

**Table 4. Control signal usage in LVCMOS slave FIFO state machine**

EZ-USB&trade; FX pin  | Function       | Description
:-------------        | :------------  | :--------------
P0CLK                 | PCLK           | LVCMOS clock signal
P0CTL0                | SLCS#          | Active low chip select signal. Asserted (low) by the master/FPGA when communicating with the EZ-USB&trade; FX device
P0CTL1                | SLWR#          | Active low write enable signal. Asserted (low) by the master/FPGA when sending any data to the EZ-USB&trade; FX device
P0CTL2                | SLOE#          | Active low output enable signal
P0CTL3                | SLRD#          | Active low read enable signal. Not used in this application as data is only being received by the EZ-USB&trade; FX device
P0CTL5                | FLAGA          | Active low DMA ready indication for currently addressed thread <br> For write operations, signal behaves as a full flag (asserted when buffer is full) <br> For read operations, signal behaves as empty flag (asserted when buffer is empty)
P0CTL7                | PKTEND#        | Active low packet end signal. Asserted (low) when the FPGA/master wants to terminate the ongoing DMA transfer
P1CTL9                | A0             | LS bit of 5-bit address bus used to select thread
P1CTL5                | A4             | MS bit of 5-bit address bus used to select thread
P1CTL6                | A3             | Bit 2 of 5-bit address bus used to select socket
P1CTL7                | A2             | Bit 1 of 5-bit address bus used to select socket
P1CTL8                | A1             | Bit 0 of 5-bit address bus used to select socket

<br>


#### I2C registers

FPGA implementation uses a set of predefined I2C register addresses for data flow configuration and handshake. The table below captures the I2C registers used and their corresponding descriptions.

**Table 5. I2C registers**

Sr. # | Register | Default value | FPGA register address offset | Description
:-----|:---------|---------------|------------------------------|-------------
1     | RTL Version  | 0x00    | 0x00  | RTL version; update after every RTL change <br> Bit 7-4: Major version <br> Bit 3-0: Minor version
2     | Active device mask byte 0  | 0x00   | 0x08   | Each bit corresponds to a device (peripheral from which FPGA receives data and transmits to FX <br> Bit 0: device 0, Bit 7: device 7 <br> If bit is high, the device is active and FPGA serves this device <br> If bit is 0, the device is ignored by FSM <br> FSM serves devices in round robin manner <br> Example: If FPGA needs to serve devices 0, 1, 2 and 3, bits 0 to 3 must be high
3     | Active device mask byte 1  | 0x00 | 0x09   | Same as above
4     | Active device mask byte 2  | 0x00 | 0x0A   | Same as above
5     | Active device mask byte 3  | 0x00 | 0x0B   | Same as above

<br>

**Table 6. Device-specific registers**

Sr. # | Register   | Default Value | FPGA register address offset | Description
------|------------|--------------|-------------------|-------------
1     | Stream enable | 0x00 | 0x00 | Enables,disables, or restarts streaming <br> Bit 7: Slfifo out enable (1 = TX, 0 = RX) <br> Bit 2: Stop stream immediately (app stop) <br> Bit 1: Start/Stop stream (1 = Start, 0 = Stop) <br> Bit 0: Soft reset (DMA reset, not used)
3     | Image height info  | 0x20   | 0x01 | Image height info register
5     | Image width info   | 0x20   | 0x02 | Image width info register
17    | Device X thread info | 0x00 | 0x03 | Thread Info <br> Bit 1-0: Thread to which the device is mapped
19    | Device X socket info | 0x00 | 0x04 | Socket Info <br> Bit 2-0: Socket to which the device is mapped
23    | Device X buffer size info LB | 0x00 | 0x05 | Device X buffer size (lower byte). Default: 1024 bytes
24    | Device X buffer size info UB | 0x04 | 0x06 | Device X buffer size (upper byte)

<br>


## Compile-time configurations

This application's functionality can be customized by setting variables in *Makefile* or by configuring them through `make` CLI arguments.

- Run the `make build` command or build the project in your IDE to compile the application and generate a USB bootloader-compatible binary. This binary can be programmed onto the EZ-USB&trade; FX20 device using the EZ-USB&trade; Control Center application

- Run the `make build BLENABLE=no` command or set the variable in *Makefile* to compile the application and generate the standalone binary. This binary can be programmed onto the EZ-USB&trade; FX20 device through the SWD interface using the OpenOCD tool. For more details, see the [EZ-USB&trade; FX20 SDK user guide](https://www.infineon.com/fx20)

- Choose between the **Arm&reg; Compiler** or the **GNU Arm&reg; Embedded Compiler** build toolchains by setting the `TOOLCHAIN` variable in *Makefile* to `ARM` or `GCC_ARM` respectively. If you set it to `ARM`, ensure to set `CY_ARM_COMPILER_DIR` as a make variable or environment variable, pointing to the path of the compiler's root directory

By default, the application is configured to receive data from a 32-bit wide LVCMOS interface in DDR mode and make a USB 3.2 Gen2x2 (20 Gbps) data connection. Additional settings can be configured through macros specified by the `DEFINES` variable in *Makefile*:

**Table 8. Macro descriptions**

Macro name           |    Description                           | Allowed values
:-------------       | :------------                            | :--------------
`USB_CONN_TYPE`      | Choose USB connection speed from a set of options | `CY_USBD_USB_DEV_SS_GEN2X2` for USB 3.2 Gen2x2<br>`CY_USBD_USB_DEV_SS_GEN2` for USB 3.2 Gen2x1<br> `CY_USBD_USB_DEV_SS_GEN1X2` for USB 3.2 Gen1x2<br> `CY_USBD_USB_DEV_SS_GEN1` for USB 3.2 Gen1x1<br> `CY_USBD_USB_DEV_HS` for USB 2.0 HS<br> `CY_USBD_USB_DEV_FS` for USB 1.1 FS
`FPGA_ENABLE`        | Select FPGA as data source               | '1u' if FPGA is interfaced to the EZ-USB&trade; FX20 <br> '0u' to disable the FPGA interface
`USBFS_LOGS_ENABLE`  | Enable debug logs through USBFS port     | '1u' for debug logs over USBFS <br> '0u' for debug logs over UART (SCB1)
`FPGA_CONFIG_EN`     | Enable FPGA configuration                | '1u' to enable FPGA configuration by the FX device <br> '0u' to disable FPGA configuration using the FX device

<br>


## FPGA configuration


### FPGA configuration on the J484 development kit

The Ti180 FPGA configures itself by reading data from the on-board SPI flash memory on the J484 Development Kit. The bitfile used in this application can be programmed to the J484 kit using the Efinity Programmer tool. For more details, see the [J484 kit user guide](https://www.efinixinc.com/products-devkits-titaniumti180j484.html).

On every bootup, EZ-USB&trade; FX uses the INT_RESET pin to reset the FPGA and causes it to load the bitfile from the SPI flash memory. Once the Ti180 FPGA has configured itself, it asserts the CDONE pin high to indicate the configuration is complete. The FX application waits until high status is detected on the CDONE pin before moving to the next steps.

**Table 5. GPIO for checking FPGA configuration on KIT_FX20_FMC_001 DVK**

EZ-USB&trade; FX20 pin | Function        | Description
:-------------         | :------------   | :--------------
P4_3                   | INT_RESET#      | Active low signal. EZ-USB&trade; FX device asserts to reset the FPGA
P4_4                   | CDONE#          | Active high signal. FPGA asserts when the configuration is complete

<br>


### FPGA configuration on EZ-USB&trade; FX20 USB MIPI camera demo kit

This code example can be adapted to work on the [FX20 USB MIPI camera demo kit](https://www.infineon.com/assets/row/public/documents/24/44/infineon-ez-usb-fx20-demo-board-demo-fx20-mipi-001-usermanual-en.pdf) where the FPGA bitfile is stored on a Quad SPI (QSPI) flash memory connected to the FX20 device. In this case, FPGA is configured in passive serial mode while FX20 reads the bitfile content from the QSPI memory.


#### Programming FPGA bitfile on the EZ-USB&trade; FX20 USB MIPI camera demo kit

The FPGA binary can be programmed to the external flash on the EZ-USB&trade; FX20 DVK using the EZ-USB&trade; FX20 USB Bootloader. Perform the following steps to program the binary file to the external flash.

> **Note:** The following steps are assuming that the device is pre-programmed with the **EZ-USB&trade; FX20 USB Bootloader**.

1. Switch the FX20 device into bootloader mode by resetting it while keeping the PMODE switch pressed
2. Launch the EZ-USB&trade; FX Control Center application and select the **EZ-USB FX BOOTLOADER** device
3. Select **Program** > **External SPI Flash** from the menu bar and and browse to the FPGA bitfile in bin format
4. Wait until programming is completed and verify the status


#### FPGA configuration in passive serial mode

To enable FPGA configuration in passive serial mode with EZ-USB&trade; FX, set `ENABLE_FPGA_CONFIG` in *cy_fpga.h* to 1.

FPGA configuration can be performed using the SMIF block of FX. SMIF (in x4 or Quad mode) interface is used for downloading the FPGA configuration binary on every bootup. FPGA binary files supports passive serial x4 configuration mode.

Steps to configure FPGA (in passive serial x4 mode):

1. EZ-USB&trade; FX device deasserts the CRESET pin
2. EZ-USB&trade; FX device starts sending dummy SMIF (in x4 or Quad mode) clock to read the FPGA bitfile from the SPI flash
3. FPGA listens to the data on the SMIF lines and configures itself
4. FPGA asserts CDONE when configuration is complete

**Table 6. GPIOs used for configuring FPGA on FX20 USB MIPI camera demo kit**

EZ-USB&trade; FX20 pin | Function       | Description
:-------------         | :------------  | :--------------
P4_4                   | CDONE          | Active high signal; FPGA asserts when FPGA configuration is complete
P4_3                   | CRESET         | Active low signal; the EZ-USB&trade; FX device asserts to reset the FPGA
P6_4                   | CSI (PROG#)    | Active high signal; PROGRAM# is connected to CSI pin of FPGA (kept high)
P6_3                   | SSN            | SPI Slave Select signal for FPGA configuration
P11_5                  | SOFTRESET      | Software reset signal for FPGA


### FPGA bitfile information

**Table 7. Bitfile description**

Bitfile    | Description       | Supported features
:------    | :------------     | :-------------
*fxn_ti180_sdk_multi_cam_ref_des_lvcmos_sdr_wl_5bit_clk_74m.hex* | LVCMOS WideLink   | LVCMOS SDR WideLink, 74.5 MHz clock


### Testing basic operation

The master initiates a write/read request according to the synchronous slave FIFO protocol.

1. Send an OUT transfer from EZ-USB&trade; FX Control Center on a selected endpoint

   The FPGA read this data and loops it back to the corresponding IN EP

2. Perform a data transfer operation on the IN endpoint to complete the loopback operation


## Application files

**Table 8. Application resources**

File name              | Description
-----------------------|-------------
*main.c*               | Main source file containing system initialization, task creation, and hardware setup
*cy_usb_app.c*         | USB application layer implementation with DMA callbacks and data flow management
*cy_usb_app.h*         | Header file with USB application constants, data structures, and function declarations
*cy_gpif_header.h*     | Auto-generated GPIF configuration data for synchronous slave FIFO protocol (do not modify)
*cy_usb_descriptors.c* | USB device descriptors for SuperSpeed and High-Speed enumeration
*cy_fpga.c*            | FPGA configuration and control implementation supporting both active and passive serial modes
*cy_fpga.h*            | FPGA configuration header with pin definitions and configuration structures
*cy_app_i2c.c*         | I2C master implementation for FPGA communication and device management
*cy_app_i2c.h*         | I2C interface header with FPGA register map and communication protocols
*cy_usb_qspi.c*        | QSPI/SMIF interface implementation for external flash operations and FPGA bitfile storage
*cy_usb_qspi.h*        | QSPI interface header with flash configuration and pin definitions
*cy_app_utils.c*       | Utility functions for error handling, logging, and USB event management
*cy_app_utils.h*       | Utility macros and function declarations for debugging and system utilities
*cm0_code.c*           | Cortex-M0+ startup code binary data
*app_version.h*        | Application version definitions and build information
*heap_usage.c*         | Memory usage monitoring and heap analysis utilities (GCC_ARM only)
*FreeRTOSConfig.h*     | FreeRTOS kernel configuration with power management and debugging support
*Makefile*             | GNU make build script with compile-time configuration options

<br>


## Related resources

Resources  | Links
-----------|----------------------------------
Application notes  | [AN237841](https://www.infineon.com/dgdl/Infineon-Getting_started_with_EZ_USB_FX20_FX10_FX5N_FX5-ApplicationNotes-v01_00-EN.pdf?fileId=8ac78c8c956a0a470195a515c54916e1) – Getting started with EZ-USB&trade; FX20/FX10/FX5N/FX5
Code examples  | [Using ModusToolbox&trade;](https://github.com/Infineon/Code-Examples-for-ModusToolbox-Software) on GitHub
Device documentation | [EZ-USB&trade; FX20 datasheets](https://www.infineon.com/fx20)
Development kits | Select your kits from the [Evaluation board finder](https://www.infineon.com/cms/en/design-support/finder-selection-tools/product-finder/evaluation-board)
Libraries on GitHub  | [mtb-pdl-cat1](https://github.com/Infineon/mtb-pdl-cat1) – Peripheral Driver Library (PDL)
Middleware on GitHub  | [usbfxstack](https://github.com/Infineon/usbfxstack) – USBFX Stack middleware library and documents
Tools  | [ModusToolbox&trade;](https://www.infineon.com/modustoolbox) – ModusToolbox&trade; software is a collection of easy-to-use libraries and tools enabling rapid development with Infineon MCUs for applications ranging from wireless and cloud-connected systems, edge AI/ML, embedded sense and control, to wired USB connectivity using PSOC&trade; Industrial/IoT MCUs, AIROC&trade; Wi-Fi and Bluetooth&reg; connectivity devices, XMC&trade; Industrial MCUs, and EZ-USB&trade;/EZ-PD&trade; wired connectivity controllers. ModusToolbox&trade; incorporates a comprehensive set of BSPs, HAL, libraries, configuration tools, and provides support for industry-standard IDEs to fast-track your embedded application development

<br>


## Other resources

Infineon provides a wealth of data at [www.infineon.com](https://www.infineon.com) to help you select the right device, and quickly and effectively integrate it into your design.


## Document history

Document title: *CE241359* – *EZ-USB&trade; FX20: 5-bit synchronous slave FIFO application*

 Version | Description of change
 ------- | ---------------------
 1.0.0   | New code example
 1.0.1   | Corrected code example documentation

<br>


All referenced product or service names and trademarks are the property of their respective owners.

The Bluetooth&reg; word mark and logos are registered trademarks owned by Bluetooth SIG, Inc., and any use of such marks by Infineon is under license.

PSOC&trade;, formerly known as PSoC&trade;, is a trademark of Infineon Technologies. Any references to PSoC&trade; in this document or others shall be deemed to refer to PSOC&trade;.

---------------------------------------------------------

© Cypress Semiconductor Corporation, 2025. This document is the property of Cypress Semiconductor Corporation, an Infineon Technologies company, and its affiliates ("Cypress").  This document, including any software or firmware included or referenced in this document ("Software"), is owned by Cypress under the intellectual property laws and treaties of the United States and other countries worldwide.  Cypress reserves all rights under such laws and treaties and does not, except as specifically stated in this paragraph, grant any license under its patents, copyrights, trademarks, or other intellectual property rights.  If the Software is not accompanied by a license agreement and you do not otherwise have a written agreement with Cypress governing the use of the Software, then Cypress hereby grants you a personal, non-exclusive, nontransferable license (without the right to sublicense) (1) under its copyright rights in the Software (a) for Software provided in source code form, to modify and reproduce the Software solely for use with Cypress hardware products, only internally within your organization, and (b) to distribute the Software in binary code form externally to end users (either directly or indirectly through resellers and distributors), solely for use on Cypress hardware product units, and (2) under those claims of Cypress's patents that are infringed by the Software (as provided by Cypress, unmodified) to make, use, distribute, and import the Software solely for use with Cypress hardware products.  Any other use, reproduction, modification, translation, or compilation of the Software is prohibited.
<br>
TO THE EXTENT PERMITTED BY APPLICABLE LAW, CYPRESS MAKES NO WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, WITH REGARD TO THIS DOCUMENT OR ANY SOFTWARE OR ACCOMPANYING HARDWARE, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE.  No computing device can be absolutely secure.  Therefore, despite security measures implemented in Cypress hardware or software products, Cypress shall have no liability arising out of any security breach, such as unauthorized access to or use of a Cypress product. CYPRESS DOES NOT REPRESENT, WARRANT, OR GUARANTEE THAT CYPRESS PRODUCTS, OR SYSTEMS CREATED USING CYPRESS PRODUCTS, WILL BE FREE FROM CORRUPTION, ATTACK, VIRUSES, INTERFERENCE, HACKING, DATA LOSS OR THEFT, OR OTHER SECURITY INTRUSION (collectively, "Security Breach").  Cypress disclaims any liability relating to any Security Breach, and you shall and hereby do release Cypress from any claim, damage, or other liability arising from any Security Breach.  In addition, the products described in these materials may contain design defects or errors known as errata which may cause the product to deviate from published specifications. To the extent permitted by applicable law, Cypress reserves the right to make changes to this document without further notice. Cypress does not assume any liability arising out of the application or use of any product or circuit described in this document. Any information provided in this document, including any sample design information or programming code, is provided only for reference purposes.  It is the responsibility of the user of this document to properly design, program, and test the functionality and safety of any application made of this information and any resulting product.  "High-Risk Device" means any device or system whose failure could cause personal injury, death, or property damage.  Examples of High-Risk Devices are weapons, nuclear installations, surgical implants, and other medical devices.  "Critical Component" means any component of a High-Risk Device whose failure to perform can be reasonably expected to cause, directly or indirectly, the failure of the High-Risk Device, or to affect its safety or effectiveness.  Cypress is not liable, in whole or in part, and you shall and hereby do release Cypress from any claim, damage, or other liability arising from any use of a Cypress product as a Critical Component in a High-Risk Device. You shall indemnify and hold Cypress, including its affiliates, and its directors, officers, employees, agents, distributors, and assigns harmless from and against all claims, costs, damages, and expenses, arising out of any claim, including claims for product liability, personal injury or death, or property damage arising from any use of a Cypress product as a Critical Component in a High-Risk Device. Cypress products are not intended or authorized for use as a Critical Component in any High-Risk Device except to the limited extent that (i) Cypress's published data sheet for the product explicitly states Cypress has qualified the product for use in a specific High-Risk Device, or (ii) Cypress has given you advance written authorization to use the product as a Critical Component in the specific High-Risk Device and you have signed a separate indemnification agreement.
<br>
Cypress, the Cypress logo, and combinations thereof, ModusToolbox, PSoC, CAPSENSE, EZ-USB, F-RAM, and TRAVEO are trademarks or registered trademarks of Cypress or a subsidiary of Cypress in the United States or in other countries. For a more complete list of Cypress trademarks, visit www.infineon.com. Other names and brands may be claimed as property of their respective owners.
