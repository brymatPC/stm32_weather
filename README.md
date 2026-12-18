# STM32 Weather Station Project
This projects is intended to explore the following areas:
* Use STM Sub-GHz radio to receive data from various weather sensors, from Ambient Weather and EcoWitt
* Use of Ethernet enabled STM32 microcontroller
* Use of YRShell for development and debugging

# Parts / Tools
* STM Sub-GHz radio evaluation kit - I-XNUCLEO-S2915A1
* STM32 Microcontroller development kit - NUCLEO-F439ZI
* IDE - VSCode
* ToolChain - STM Cube for VSCode
* HW Bring-up - STM CubeMx
    * Middleware - X-CUBE-SUBG2
    * Middleware - LWiP

# References
* [YRShell](https://github.com/brymatpc/YRShell.git) - Simple command line shell
* [RTL-433](https://github.com/merbanan/rtl_433) - Excellent resource for decoding a variety of wireless sensors

# Hardware Modifications
## I-XNUCLEO-S2915A1
* Use optional pin for CSN
    * Move R13 to R9
* Use optional pin for SCLK
    * Move R11 to R6
* Enable LED
    * Populate R17

## NUCLEO-F439ZI
* Use optional pin for SPI1 MOSI
    * Remove SB121
    * Populate SB122

# GPIO Mapping
* CN8 - S2915A1
    * SKY66420  CSD  - GPIO0 - A0  - PA3
    * SKY66420  CPS  - GPIO1 - A2  - PC3
    * SKY66420  CTX  - GPIO2 - A3  - PF3
    * STLP     GPIO3 - GPIO3 - A5  - PF10
* CN5 - S2915A1
    * STLP SCLK  - D13 - PA5
    * STLP MISO  - D12 - PA6
    * STLP MOSI  - D11 - PB5
    * STLP CSN   - D10 - PD14
    * LED        - D9  - PD15
* CN9 - S2915A1
    * STLP SDN   - D7  - PF13
    * M95640 NS    - D5  - PE11

# Target Sensors
* From RTL-433: ` ["-d", ":00000001", "-M", "time:iso:utc:tz", "-M", "level", "-f", "915M", "-F", "json", "-F", "http", "-R", "142", "-R", "219", "-R", "113", "-R", "78", "-R", "221"]`
* Fine Offset Electronics/ECOWITT WH51, Soil Moisture Sensor
    * rtl_433 device 142
    * modulation FSK_PULSE_PCM
    * short_width 58
    * long width 58
* Fine Offset Electronics WH45 air quality sensor
    * rtl_433 device 219
    * modulation FSK_PULSE_PCM
    * short_width 58
    * long width 58
* Ambient Weather WH31E Thermo-Hygrometer Sensor, EcoWitt WH40 rain gauge, WS68 weather station
    * rtl_433 device 113
    * modulation FSK_PULSE_PCM
    * short_width 56
    * long width 56
* Fine Offset Electronics, WH25, WH32, WH32B, WN32B, WH24, WH65B, HP1000, Misol WS2320 Temperature/Humidity/Pressure Sensor
    * rtl_433 device 78
    * modulation FSK_PULSE_PCM
    * short_width 58
    * long width 58
* Fine Offset Electronics WN34S/L/D and Froggit DP150/D35 temperature sensor
    * rtl_433 device 221
    * modulation FSK_PULSE_PCM
    * short_width 58
    * long width 58

