#include "S2LPInterface.h"
#include "SimpleLogger.h"

extern "C" {
    #include "s2lp.h"
}
#include "S2LP_General.h"
#include "S2LP_PktBasic.h"
#include "s2915a1.h"

S2LPInterface::S2LPInterface(PacketDecoder &packetDecoder) :
    m_initialized(false),
    m_radioInitialized(false),
    m_state(S2LP_OFF),
    m_packetDecoder(packetDecoder),
    m_eepromPresent(false),
    m_oscillatorOffset(0),
    m_startRadioRequest(false),
    m_stopRadioRequest(false)
{
    m_timer.setInterval(2000);
    m_fifoTimer.setInterval(2000);
}

S2LPInterface::~S2LPInterface() {

}

bool S2LPInterface::idEeprom() {
    uint32_t status;
    bool eepromPresent = false;

    status = S2915A1_EEPROM_IsReady(EEPROM_INSTANCE);

    if(status == 1) {
        eepromPresent = true;
    } else {
        // Reset SRWD register to see if the EEPROM is actually there
        BSP_EEPROM_WriteEnable(EEPROM_INSTANCE);
        HAL_Delay(1);
        BSP_EEPROM_SetSrwd(EEPROM_INSTANCE);
        HAL_Delay(1);
        status = S2915A1_EEPROM_IsReady(EEPROM_INSTANCE);;
        if(status == 1) {
            eepromPresent = true;
        }
    }
    return eepromPresent;
}

void S2LPInterface::idRfBoard() {
    if(!m_eepromPresent) {
        S2LPRadioSetXtalFrequency(XTAL_FREQUENCY);
        LOG_WARNING("S2915A1 EE is not present, using defaults");
    } else {
        //read the memory and set the variable
        uint8_t tmpBuffer[32];
        float foffset=0;

        S2915A1_EEPROM_ReadPage(EEPROM_INSTANCE, 0x0000, 32, tmpBuffer);
        if(tmpBuffer[0]==0 || tmpBuffer[0]==0xFF) {
            // EEPROM is blank, use defaults
            S2LPRadioSetXtalFrequency(XTAL_FREQUENCY);
            LOG_WARNING("S2915A1 EE is present but blank, using defaults");
            return;
        }
        // Oscillator field is not used (tmpBuffer[1]), use default value
        S2LPRadioSetXtalFrequency(XTAL_FREQUENCY);
        // TCXO field is not used (tmpBuffer[31])
        // RF Module Band is not used (tmpBuffer[3])
        // Range Ext Type is not used (tmpBuffer[5])

        // Load crystal offset register
        S2915A1_EEPROM_ReadPage(EEPROM_INSTANCE, 0x0021, 4, tmpBuffer);
        for(uint8_t i=0; i < 4; i++) {
            ((uint8_t*)&foffset)[i] = tmpBuffer[3-i];
        }
        m_oscillatorOffset = (int32_t)foffset;
        LOG_INFO("S2915A1 EEprom Offset: %d", m_oscillatorOffset);
    }
}

void S2LPInterface::init() {
    // Register peripherals and GPIO
    S2915A1_RADIO_Init();

    // Initialize SPI Bus
    if( S2LP_Init() != S2LP_OK) {
        while(1){};
    }

    // Initialize EEPROM GPIO
    S2915A1_EEPROM_Init(EEPROM_INSTANCE);

    // Set the range extender pins
    S2915A1_RADIO_RangeExtGpioInit();

    // uC IRQ enable
    //S2915A1_RADIO_IoIrqEnable(GpioIrq);

    S2915A1_LED_Off(S2915A1_LED);
    m_initialized = true;
}

void S2LPInterface::slice() {
    uint16_t status;
    switch(m_state) {
    case States::S2LP_OFF:
        if(m_initialized) {
            m_state = S2LP_RESTART;
        }
        break;
    case States::S2LP_RESTART:
        S2915A1_RADIO_EnterShutdown();
        m_timer.setInterval(25);
        m_state = S2LP_RESTART_WAIT;
        break;
    case States::S2LP_RESTART_WAIT:
        if(m_timer.hasIntervalElapsed()) {
            m_timer.setInterval(2000);
            S2915A1_RADIO_ExitShutdown();
            m_startupTime = HAL_GetTick();
            m_state = S2LP_READY_WAIT;
        }
        break;
    case States::S2LP_READY_WAIT:
        S2LPRefreshStatus();
        if(g_xStatus.MC_STATE == MC_STATE_READY) {
            LOG_INFO("Took %u ms for radio to be ready", (HAL_GetTick() - m_startupTime));
            m_state = S2LP_GET_VERSION;
        }
        // TODO: Add timeout mechanism
        break;
    case States::S2LP_GET_VERSION:
        {
        uint8_t tmp;
        S2LP_ReadRegister(0xF1, 1, &tmp);
        LOG_INFO("S2LP Chip Version: 0x%02X", tmp);
        m_state = S2LP_CHECK_EEPROM;
        }
        break;
    case States::S2LP_CHECK_EEPROM:
        m_eepromPresent = idEeprom();
        m_state = S2LP_INIT_FREQ;
        break;
    case States::S2LP_INIT_FREQ:
        idRfBoard();
        m_state = S2LP_IDLE;
        break;
    case States::S2LP_IDLE:
        if(m_startRadioRequest) {
            m_startRadioRequest = false;
            if(m_radioInitialized) {
                m_fifoTimer.setInterval(2000);
                S2915A1_LED_On(S2915A1_LED);
                m_state = States::S2LP_RUNNING;
            }
        }
        break;
    case States::S2LP_RUNNING:
        if(m_fifoTimer.isNextInterval()) {
            m_state = States::S2LP_CHECK_FIFO;
        } else if(m_stopRadioRequest) {
            m_stopRadioRequest = false;
            LOG_INFO("Stopping radio");
            S2LP_SendCommand(0x67);
            S2915A1_LED_Off(S2915A1_LED);
            m_state = States::S2LP_IDLE;
        }
        break;
    case States::S2LP_CHECK_FIFO:
        status = S2LP_ReadRegister(0x90, 1, &m_numFifoBytes);
        if(m_numFifoBytes == 0) {
            if((status & 0x0060) == 0) {
                LOG_INFO("Fifo Empty, status: 0x%04X", status);
            }
            m_state = States::S2LP_RUNNING;
        } else {
            if(m_numFifoBytes > MAX_FIFO_BYTES) {
                m_numFifoBytes = MAX_FIFO_BYTES;
            }
            m_state = States::S2LP_READ_FIFO;
        }
        break;
    case States::S2LP_READ_FIFO:
        S2LP_ReadFIFO(m_numFifoBytes, m_fifoBuf);
        m_state = States::S2LP_READ_RSSI;
        break;
    case States::S2LP_READ_RSSI:
        status = S2LP_ReadRegister(0xA2, 1, &m_rawRssi);
        m_state = States::S2LP_PARSE;
        break;
    case States::S2LP_PARSE:
        m_packetDecoder.parse(m_fifoBuf, m_numFifoBytes, calcRssi(m_rawRssi));
        m_state = States::S2LP_COMPLETE;
        break;
    case States::S2LP_COMPLETE:
        // Restart reception
        S2LP_SendCommand(0x61);
        m_state = States::S2LP_RUNNING;
        break;
    }
}


void S2LPInterface::initRadio() {
    if(m_state != S2LP_IDLE) {
        LOG_WARNING("Not in idle state, can't initialize radio");
        return;
    }
    SRadioInit xRadioInit;
    uint8_t err;
    uint8_t buffer[255];
    uint8_t cRegAddress;
    uint8_t cNbBytes;

    xRadioInit.lFrequencyBase = 915000000 + m_oscillatorOffset;
    xRadioInit.xModulationSelect = MOD_2FSK;
    xRadioInit.lDatarate = 17200;
    xRadioInit.lFreqDev = 33500;
    xRadioInit.lBandwidth = 250000;

    err = S2LPRadioInit(&xRadioInit);
    LOG_INFO("S2LPRadioInit - freq: %u, ret %u", xRadioInit.lFrequencyBase, err);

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
    m_radioInitialized = true;
}

void S2LPInterface::start() {
    if(!m_radioInitialized) {
        LOG_WARNING("Radio not initialized, can't start");
        return;
    }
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
    S2915A1_RADIO_RangeExtOperate(FEM_RX);

    S2LPPacketHandlerSetRxMode((DirectRx) 0x00);
    LOG_INFO("S2LPDirectRfSetRxMode");
    HAL_Delay(10);

    S2LPCmdStrobeCommand(CMD_RX);
    LOG_INFO("S2LPInterface::start");

    m_startRadioRequest = true;
}

void S2LPInterface::stop() {
    m_stopRadioRequest = true;
}

int S2LPInterface::calcRssi(uint8_t rssiReg) {
    int rssi = (int) rssiReg;
    return (rssi - 146);
}

void S2LPInterface::dumpEeprom() {
    uint8_t tmpBuffer[32];
    uint32_t status;

    status = S2915A1_EEPROM_IsReady(EEPROM_INSTANCE);

    if(status == 1) {
        LOG_INFO("S2LP EEPROM is Ready");
    } else {
        LOG_WARNING("S2LP EEPROM is not ready, status 0x%08X", status);
    }

    S2915A1_EEPROM_ReadPage(EEPROM_INSTANCE, 0x0000, 32, tmpBuffer);

    LOG_INFO("S2LP EEPROM (0-7)  : 0x%02X%02X%02X%02X%02X%02X%02X%02X", tmpBuffer[0], tmpBuffer[1], tmpBuffer[2], tmpBuffer[3], tmpBuffer[4], tmpBuffer[5], tmpBuffer[6], tmpBuffer[7]);
    //LOG_INFO("S2LP EEPROM (8-15) : 0x%02X%02X%02X%02X%02X%02X%02X%02X", tmpBuffer[8], tmpBuffer[9], tmpBuffer[10], tmpBuffer[11], tmpBuffer[12], tmpBuffer[13], tmpBuffer[14], tmpBuffer[15]);
    LOG_INFO("S2LP EEPROM (31) : 0x%02X", tmpBuffer[31]);

    S2915A1_EEPROM_ReadPage(EEPROM_INSTANCE, 0x0021, 4, tmpBuffer);
    LOG_INFO("S2LP EEPROM 0x0021 (0-3)  : 0x%02X%02X%02X%02X", tmpBuffer[0], tmpBuffer[1], tmpBuffer[2], tmpBuffer[3]);
}