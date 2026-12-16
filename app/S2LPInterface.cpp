#include "S2LPInterface.h"
#include "SimpleLogger.h"

#include "s2lp.h"
#include "S2LP_PktBasic.h"
#include "s2915a1.h"
#include "s2lp_management.h"

S2LPInterface::S2LPInterface() :
    m_initialized(false)
{
    m_timer.setInterval(2000);
}

S2LPInterface::~S2LPInterface() {

}

void S2LPInterface::init() {
    /* Initialize the SDN pin micro side */
    S2915A1_RADIO_Init();

    if( S2LP_Init() != S2LP_OK)
    {
    /* Initialization Error */
        while(1){};
    }

    /* EepromSpiInitialization(); */
    S2915A1_EEPROM_Init(EEPROM_INSTANCE);

    /* S2LP ON */
    S2915A1_RADIO_EnterShutdown();
    HAL_Delay(10);
    S2915A1_RADIO_ExitShutdown();

    S2LP_ManagementIdentificationRFBoard();

    /* if needed this will set the range extender pins */
    S2LP_ManagementRangeExtInit();

    /* uC IRQ enable */
    //S2915A1_RADIO_IoIrqEnable(GpioIrq);
    m_initialized = true;
}

void S2LPInterface::slice() {
}


void S2LPInterface::initRadio()
{


    SRadioInit xRadioInit;
    uint8_t err;
    uint8_t buffer[255];
    uint8_t cRegAddress;
    uint8_t cNbBytes;

    xRadioInit.lFrequencyBase = 915000000;
    xRadioInit.xModulationSelect = MOD_2FSK;
    xRadioInit.lDatarate = 17200;
    xRadioInit.lFreqDev = 33500;
    xRadioInit.lBandwidth = 250000;

    err = S2LPRadioInit(&xRadioInit);
    LOG_INFO("S2LPRadioInit ret %u", err);

    // CS_BLANKING enabled
    cRegAddress = 0x1F;
    cNbBytes = 1;
    buffer[0] = 55;
    S2LPSpiWriteRegisters(cRegAddress, cNbBytes, buffer);
    HAL_Delay(10);
    // SQI timeout mask
    cRegAddress = 0x39;
    cNbBytes = 1;
    buffer[0] = 40;
    S2LPSpiWriteRegisters(cRegAddress, cNbBytes, buffer);
    HAL_Delay(10);
    // SQI Enabled
    cRegAddress = 0x37;
    cNbBytes = 1;
    buffer[0] = 1;
    S2LPSpiWriteRegisters(cRegAddress, cNbBytes, buffer);
    HAL_Delay(10);
    // Set min RSSI
    cRegAddress = 0x18;
    cNbBytes = 1;
    buffer[0] = 16;
    S2LPSpiWriteRegisters(cRegAddress, cNbBytes, buffer);
    HAL_Delay(10);

    LOG_INFO("initRadio called");
}

void S2LPInterface::start() {
    PktBasicInit xBasicInit;
    uint8_t buffer[255];
    uint8_t cRegAddress;
    uint8_t cNbBytes;
    SGpioInit xGpio;

    xGpio.xS2LPGpioPin = (S2LPGpioPin)(3);
    xGpio.xS2LPGpioMode = (S2LPGpioMode)(3);
    xGpio.xS2LPGpioIO = (S2LPGpioIO)(S2LP_GPIO_DIG_OUT_RX_STATE);
    S2LPGpioInit(&xGpio);
    LOG_INFO("S2LPGpioInit");
    HAL_Delay(10);

    // Enable dynamic carrier sense
    // cRegAddress = 0x17;
    // cNbBytes = 1;
    // buffer[0] = 0xEB;
    // S2LPSpiWriteRegisters(cRegAddress, cNbBytes, buffer);
    // HAL_Delay(10);

    // 8 2 bit '01' pairs
    xBasicInit.xPreambleLength = 8;
    // AA 2D D4
    xBasicInit.xSyncLength = 24;
    xBasicInit.lSyncWords = 0xAA2DD400;
    xBasicInit.xFixVarLength = SFunctionalState::S_DISABLE;
    xBasicInit.cExtendedPktLenField = SFunctionalState::S_DISABLE;
    xBasicInit.xCrcMode = BasicCrcMode::PKT_NO_CRC;
    xBasicInit.xAddressField = SFunctionalState::S_DISABLE;
    xBasicInit.xFec = SFunctionalState::S_DISABLE;
    xBasicInit.xDataWhitening = SFunctionalState::S_DISABLE;

    S2LPPktBasicInit(&xBasicInit);
    LOG_INFO("S2LPPktBasicInit");
    HAL_Delay(10);

    // Set packet length to 24 bytes
    cRegAddress = 0x31;
    cNbBytes = 2;
    buffer[0] = 0;
    buffer[1] = 24;
    S2LPSpiWriteRegisters(cRegAddress, cNbBytes, buffer);
    HAL_Delay(10);

    // Enable LNA RX mode
    S2LP_ManagementSetRangeExtender(RangeExtType::RANGE_EXT_SKYWORKS_SKY66420);
    S2LP_ConfigRangeExt(FEM_RX);

    S2LPPacketHandlerSetRxMode((DirectRx) 0x00);
    LOG_INFO("S2LPDirectRfSetRxMode");
    HAL_Delay(10);

    S2LPCmdStrobeCommand(CMD_RX);
    LOG_INFO("S2LPInterface::start");
}