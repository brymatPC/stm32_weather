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
#include "ConfigMgr.h"

#include <utility/BufferedSerial.h>

#include "main.h"

extern CRC_HandleTypeDef hcrc;

#define LOCAL_LOG_BUFFER_SIZE 8192

ConfigMgr& m_configMgr = ConfigMgr::getInstance();
YRShellSTM m_shell;
MultiplexerQ serialMux;
Ethernet m_ethernet;
UploadDataClient m_uploadClient;
TcpListener m_tcpLogger;
TcpListener m_tcpYrShell;

PacketDecoder m_packetDecoder(m_uploadClient);
S2LPInterface m_radio(m_packetDecoder);

CircularQ<char, LOCAL_LOG_BUFFER_SIZE> m_logQ;
CircularQ<char, LOCAL_LOG_BUFFER_SIZE> m_ethLogQ;

IntervalTimer m_uploadTimer;

//char* m_pjsonBuf[512];
char m_hostIp[16];

char m_route[] = "/system";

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

void initializeApp() {
    enableBackupSram();

    m_configMgr.load();

    BSerial3.begin(115200);
    BSerial3.init(*serialMux.getInQ(), *serialMux.getOutQ());

    serialMux.init();
    serialMux.set(0, nullptr, &m_logQ);
    //serialMux.set(1, &m_shell.getInq(), &m_shell.getOutq());
    m_shell.init();
    m_shell.setS2LPInterface(&m_radio);
    m_shell.setPacketDecoder(&m_packetDecoder);
    m_ethernet.init();
    m_tcpLogger.init(m_configMgr.loggerIpPort(), nullptr, &m_ethLogQ);
    m_tcpYrShell.init(m_configMgr.shellIpPort(), &m_shell.getInq(), &m_shell.getOutq());
    m_packetDecoder.init();
    m_radio.init(m_configMgr.radioRssiThreshold());

    m_uploadTimer.setInterval(32000);

    m_uploadClient.init();
    m_uploadClient.setTargetIp32(m_configMgr.uploadIpAddr());
    m_uploadClient.setTargetPort(m_configMgr.uploadIpPort());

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