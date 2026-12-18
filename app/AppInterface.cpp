#include "AppInterface.h"
#include "PacketDecoder.h"
#include "YRShellSTM.h"
#include "S2LPInterface.h"
#include "MultiplexerQ.h"
#include "Ethernet.h"
#include "RealTimeClock.h"
#include "UploadDataClient.h"

#include <utility/BufferedSerial.h>

#include "main.h"

#define LOCAL_LOG_BUFFER_SIZE 8192

YRShellSTM m_shell;
MultiplexerQ serialMux;
MultiplexerQ ethernetMux;
Ethernet m_ethernet;
PacketDecoder m_packetDecoder;
S2LPInterface m_radio(m_packetDecoder);
UploadDataClient m_uploadClient;

CircularQ<char, LOCAL_LOG_BUFFER_SIZE> m_logQ;
CircularQ<char, LOCAL_LOG_BUFFER_SIZE> m_ethLogQ;

IntervalTimer m_uploadTimer;

char m_jsonBuf[512];
char m_hostIp[16];

char m_route[] = "/system";

int logChar(char c) {
    m_logQ.put(c);
    m_ethLogQ.put(c);
    return c;
}


void updateJson() {
    uint32_t id2 = HAL_GetUIDw2();
    uint32_t id1 = HAL_GetUIDw1();
    uint32_t id0 = HAL_GetUIDw0();
    char mac[16];
    snprintf(mac, 16, "%04X%04X%04X", id2, id1, id0);
    char timeBuf[64];
    getRtc(timeBuf, 64);

    snprintf(m_jsonBuf, 512, "{\"ts\":\"%s\",\"mac\":\"%s\",\"up\":%u}", timeBuf, mac, HW_getMillis());

}

void initializeApp() {
    BSerial3.begin(115200);
    BSerial3.init(*serialMux.getInQ(), *serialMux.getOutQ());

    serialMux.init();
    serialMux.set(0, nullptr, &m_logQ);
    //serialMux.set(1, &m_shell.getInq(), &m_shell.getOutq());
    ethernetMux.init();
    ethernetMux.set(0, nullptr, &m_ethLogQ);
    ethernetMux.set(1, &m_shell.getInq(), &m_shell.getOutq());
    m_shell.init();
    m_shell.setS2LPInterface(&m_radio);
    m_shell.setPacketDecoder(&m_packetDecoder);
    m_ethernet.init(ethernetMux.getInQ(), ethernetMux.getOutQ());
    m_packetDecoder.init();
    m_radio.init();

    m_uploadTimer.setInterval(30000);

    m_uploadClient.init();
    m_uploadClient.setTargetIp("71.19.243.147");
    m_uploadClient.setTargetPort(9100);
}

void updateApp() {
    Sliceable::sliceAll();

    if(m_uploadTimer.hasIntervalElapsed()) {
        m_uploadTimer.setInterval(300000);
        bool connected = m_ethernet.isNetworkConnected();
        m_ethernet.getHostIp(m_hostIp, 16);
        m_uploadClient.updateConnectionStatus(connected, m_hostIp);
        updateJson();
        m_uploadClient.sendFile(m_route, m_jsonBuf, strlen(m_jsonBuf));
    }
}

// This callback gets triggered if the LWIP SNTP stack is initialized 
void sntp_time_callback(uint32_t sec) {
    updateRtcTimeSec(sec);
}