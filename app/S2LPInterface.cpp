#include "S2LPInterface.h"
#include "SimpleLogger.h"

extern "C" {
    #include "s2lp.h"
}
#include "S2LP_General.h"
#include "S2LP_PktBasic.h"
#include "s2915a1.h"

// EEPROM has 256 pages
#define S2915A1_EE_CONFIG_GEN_PAGE (0x00)
#define S2915A1_EE_CONFIG_OFF_PAGE (0x21)


S2LPInterface::S2LPInterface(PacketDecoder &packetDecoder) :
    m_initialized(false),
    m_radioInitialized(false),
    m_state(S2LP_OFF),
    m_packetDecoder(packetDecoder),
    m_eepromPresent(false),
    m_oscillatorOffset(0),
    m_rssiThreshold(s_DEFAULT_RSSI_THRESH),
    m_startRadioRequest(false),
    m_stopRadioRequest(false)
{
    m_timer.setInterval(2000);
    m_fifoTimer.setInterval(2000);
}

S2LPInterface::~S2LPInterface() {

}

bool S2LPInterface::checkRadioEeprom() {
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

void S2LPInterface::initRadioOscillator() {
    if(!m_eepromPresent) {
        S2LPRadioSetXtalFrequency(XTAL_FREQUENCY);
        LOG_WARNING("S2915A1 EE is not present, using defaults");
    } else {
        //read the memory and set the variable
        uint8_t tmpBuffer[32];
        float foffset=0;

        // This is here for legacy reasons, X-CUBE-SUBG2 loads config parameters from this page
        S2915A1_EEPROM_ReadPage(EEPROM_INSTANCE, S2915A1_EE_CONFIG_GEN_PAGE, 32, tmpBuffer);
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
        S2915A1_EEPROM_ReadPage(EEPROM_INSTANCE, S2915A1_EE_CONFIG_OFF_PAGE, 4, tmpBuffer);
        for(uint8_t i=0; i < 4; i++) {
            ((uint8_t*)&foffset)[i] = tmpBuffer[3-i];
        }
        m_oscillatorOffset = (int32_t)foffset;
        LOG_INFO("S2915A1 EEprom Offset: %d", m_oscillatorOffset);
    }
}

void S2LPInterface::logRadioVersion() {
    uint8_t radioPN = S2LPGeneralGetDevicePN();
    uint8_t radioVer = S2LPGeneralGetVersion();

    LOG_INFO("S2LP Radio PN: 0x%02X, Ver 0x%02X", radioPN, radioVer);
}

void S2LPInterface::init(int16_t minRssi) {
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
        logRadioVersion();
        m_state = S2LP_CHECK_EEPROM;
        break;
    case States::S2LP_CHECK_EEPROM:
        m_eepromPresent = checkRadioEeprom();
        m_state = S2LP_INIT_FREQ;
        break;
    case States::S2LP_INIT_FREQ:
        initRadioOscillator();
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
            S2LPCmdStrobeCommand(S2LPCmd::CMD_SABORT);
            S2915A1_LED_Off(S2915A1_LED);
            m_state = States::S2LP_IDLE;
        }
        break;
    case States::S2LP_CHECK_FIFO:
        m_numFifoBytes = S2LPFifoReadNumberBytesRxFifo();
        if(m_numFifoBytes == 0) {
            LOG_TRACE("Fifo Empty, status: 0x%04X", status);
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
        m_rssi = S2LPRadioGetRssidBm();
        m_state = States::S2LP_PARSE;
        break;
    case States::S2LP_PARSE:
        m_packetDecoder.parse(m_fifoBuf, m_numFifoBytes, m_rssi);
        m_state = States::S2LP_COMPLETE;
        break;
    case States::S2LP_COMPLETE:
        // Restart reception
        S2LPCmdStrobeCommand(S2LPCmd::CMD_RX);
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

    xRadioInit.lFrequencyBase = s_FREQ_BASE + m_oscillatorOffset;
    xRadioInit.xModulationSelect = MOD_2FSK;
    xRadioInit.lDatarate = s_DATA_RATE;
    xRadioInit.lFreqDev = s_FREQ_DEV;
    xRadioInit.lBandwidth = s_BANDWIDTH;

    err = S2LPRadioInit(&xRadioInit);
    LOG_INFO("Initialized radio base freq to %u Hz, ret %u", xRadioInit.lFrequencyBase, err);

    S2LPRadioCsBlanking(SFunctionalState::S_ENABLE);
    S2LPRadioEnableSQI(SFunctionalState::S_ENABLE);
    S2LPRadioSetRssiThreshdBm(m_rssiThreshold);

    LOG_INFO("Initialized radio");
    m_radioInitialized = true;
}

void S2LPInterface::start() {
    if(!m_radioInitialized) {
        LOG_WARNING("Radio not initialized, can't start");
        return;
    }
    PktBasicInit xBasicInit;
    SGpioInit xGpio;

    // Overwrite CubeMx GPIO3 configuration
    xGpio.xS2LPGpioPin = (S2LPGpioPin)(3);
    xGpio.xS2LPGpioMode = (S2LPGpioMode)(3);
    xGpio.xS2LPGpioIO = (S2LPGpioIO)(S2LP_GPIO_DIG_OUT_RX_STATE);
    S2LPGpioInit(&xGpio);
    LOG_TRACE("S2LPGpioInit");

    xBasicInit.xPreambleLength = s_PACKET_PREAMBLE_LEN;
    xBasicInit.xSyncLength = s_PACKET_SYNC_LEN;
    xBasicInit.lSyncWords = s_PACKET_SYNC_WORD;
    xBasicInit.xFixVarLength = SFunctionalState::S_DISABLE;
    xBasicInit.cExtendedPktLenField = SFunctionalState::S_DISABLE;
    xBasicInit.xCrcMode = BasicCrcMode::PKT_NO_CRC;
    xBasicInit.xAddressField = SFunctionalState::S_DISABLE;
    xBasicInit.xFec = SFunctionalState::S_DISABLE;
    xBasicInit.xDataWhitening = SFunctionalState::S_DISABLE;

    S2LPPktBasicInit(&xBasicInit);
    // Need to manually set payload length as it isn't contained within messages from sensors
    S2LPPktBasicSetPayloadLength(s_EXP_PACKET_LEN);

    LOG_TRACE("Initialized packet fields");

    // Enable LNA RX mode
    S2915A1_RADIO_RangeExtOperate(FEM_RX);

    S2LPPacketHandlerSetRxMode(DirectRx::NORMAL_RX_MODE);
    LOG_TRACE("S2LPDirectRfSetRxMode");
    S2LPCmdStrobeCommand(S2LPCmd::CMD_RX);
    LOG_INFO("Starting Radio");
    m_startRadioRequest = true;
}

void S2LPInterface::stop() {
    m_stopRadioRequest = true;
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