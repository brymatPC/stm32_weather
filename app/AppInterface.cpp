#include "AppInterface.h"
#include "PacketDecoder.h"
#include "YRShellSTM.h"
#include "S2LPInterface.h"
#include "MultiplexerQ.h"
#include "Ethernet.h"
#include "RealTimeClock.h"
#include "UploadDataClient.h"
#include "TcpListener.h"
#include "SimpleLogger.h"
#include "BackupSRAM.h"

#include <utility/BufferedSerial.h>

#include "main.h"

extern CRC_HandleTypeDef hcrc;

#define LOCAL_LOG_BUFFER_SIZE 8192

#define CONFIG_VERSION (1)

typedef struct {
    uint8_t version;
    uint32_t bootCount;
    // Needs to be padded out to 4 byte boundary
} configuration_t;

YRShellSTM m_shell;
MultiplexerQ serialMux;
Ethernet m_ethernet;
UploadDataClient m_uploadClient;
TcpListener m_tcpLogger(7000);
TcpListener m_tcpYrShell(7001);

PacketDecoder m_packetDecoder(m_uploadClient);
S2LPInterface m_radio(m_packetDecoder);

CircularQ<char, LOCAL_LOG_BUFFER_SIZE> m_logQ;
CircularQ<char, LOCAL_LOG_BUFFER_SIZE> m_ethLogQ;

IntervalTimer m_uploadTimer;

//char* m_pjsonBuf[512];
char m_hostIp[16];

char m_route[] = "/system";

configuration_t m_config = {0};

int logChar(char c) {
    m_logQ.put(c);
    m_ethLogQ.put(c);
    return c;
}

void updateJson(dataUpload2_t* upload) {
    uint32_t id2 = HAL_GetUIDw2();
    uint32_t id1 = HAL_GetUIDw1();
    uint32_t id0 = HAL_GetUIDw0();
    char mac[16];
    snprintf(mac, 16, "%04X%04X%04X", id2, id1, id0);
    char timeBuf[64];
    getRtc(timeBuf, 64);

    snprintf((char*)upload->json, MAX_UP_JSON_LEN, "{\"ts\":\"%s\",\"mac\":\"%s\",\"up\":%u}", timeBuf, mac, HW_getMillis());
    upload->len = strlen((char*)upload->json);
    strncpy((char*)upload->route, m_route, MAX_UP_ROUTE_LEN);
}

bool writeConfiguration() {
    uint32_t calcCrc = HAL_CRC_Calculate(&hcrc, (uint32_t*) &m_config, sizeof(configuration_t)/4);
    if(!writeBackupSram(4, (void*) &m_config, sizeof(configuration_t))) {
        return false;
    }
    if(!writeBackupSram(0, (void*) &calcCrc, 4)) {
        return false;
    }
    return true;
}

void loadConfiguration() {
    uint32_t crc = 0;
    if(readBackupSram(0, (void *)&crc, 4)) {
        LOG_TRACE("Config CRC is: 0x%08X", crc);
    } else {
        LOG_WARNING("Failed to read configuration CRC from backup SRAM");
        return;
    }

    if(readBackupSram(4, (void *)&m_config, sizeof(configuration_t))) {
        uint32_t calcCrc = HAL_CRC_Calculate(&hcrc, (uint32_t*) &m_config, sizeof(configuration_t)/4);
        LOG_TRACE("Calc  CRC is: 0x%08X", calcCrc);

        if(crc != calcCrc) {
            LOG_WARNING("Config CRC is invalid, resetting Config");
            m_config.version = CONFIG_VERSION;
            m_config.bootCount = 1;
            if(writeConfiguration()) {
                LOG_INFO("Config reset successful");
            } else {
                LOG_ERROR("Failed to reset config");
            }
        } else if(m_config.version < CONFIG_VERSION) {
            LOG_INFO("Upgrading config from ver 0x%02X to 0x%02X", m_config.version, CONFIG_VERSION);
            switch(m_config.version) {
            case 0x00:
                m_config.version = CONFIG_VERSION;
                m_config.bootCount = 1;
                break;
            default:
                // Nothing to do
                LOG_WARNING("No upgrade path for config ver 0x%02X", m_config.version);
                break;
            }
            if(writeConfiguration()) {
                LOG_INFO("Config upgrade successful");
            } else {
                LOG_ERROR("Failed to upgrade config");
            }
        } else {
            m_config.bootCount++;
            if(!writeConfiguration()) {
                LOG_ERROR("Failed to write config");
            }
        }
        LOG_INFO("Config: ver 0x%02X, count %u", m_config.version, m_config.bootCount);
    } else {
        LOG_WARNING("Failed to load configuration from backup SRAM");
    }
}

void initializeApp() {
    enableBackupSram();

    BSerial3.begin(115200);
    BSerial3.init(*serialMux.getInQ(), *serialMux.getOutQ());

    serialMux.init();
    serialMux.set(0, nullptr, &m_logQ);
    //serialMux.set(1, &m_shell.getInq(), &m_shell.getOutq());
    m_shell.init();
    m_shell.setS2LPInterface(&m_radio);
    m_shell.setPacketDecoder(&m_packetDecoder);
    m_ethernet.init();
    m_tcpLogger.init(nullptr, &m_ethLogQ);
    m_tcpYrShell.init(&m_shell.getInq(), &m_shell.getOutq());
    m_packetDecoder.init();
    m_radio.init();

    m_uploadTimer.setInterval(32000);

    m_uploadClient.init();
    m_uploadClient.setTargetIp("71.19.243.147");
    m_uploadClient.setTargetPort(9100);

    // Read configuration data
    loadConfiguration();

    LOG_INFO("App Initialized");
}

void updateApp() {
    Sliceable::sliceAll();

    if(m_uploadTimer.hasIntervalElapsed()) {
        m_uploadTimer.setInterval(300000);
        bool connected = m_ethernet.isNetworkConnected();
        m_ethernet.getHostIp(m_hostIp, 16);
        m_uploadClient.updateConnectionStatus(connected, m_hostIp);
        dataUpload2_t* upload = m_uploadClient.getUpload();
        if(upload) {
            updateJson(upload);
            m_uploadClient.addUpload(upload);
            //m_uploadClient.sendFile(m_route, m_jsonBuf, strlen(m_jsonBuf));
        } else {
            LOG_INFO("Upload client had no free slots");
        }
    }
}

// This callback gets triggered if the LWIP SNTP stack is initialized 
void sntp_time_callback(uint32_t sec) {
    updateRtcTimeSec(sec);
}