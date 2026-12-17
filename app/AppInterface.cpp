#include "AppInterface.h"
#include "PacketDecoder.h"
#include "YRShellSTM.h"
#include "S2LPInterface.h"
#include "MultiplexerQ.h"
#include "Ethernet.h"
#include "RealTimeClock.h"

#include <utility/BufferedSerial.h>

#include "main.h"

#define LOCAL_LOG_BUFFER_SIZE 8192

YRShellSTM m_shell;
MultiplexerQ serialMux;
MultiplexerQ ethernetMux;
Ethernet m_ethernet;
PacketDecoder m_packetDecoder;
S2LPInterface m_radio(m_packetDecoder);

CircularQ<char, LOCAL_LOG_BUFFER_SIZE> m_logQ;
CircularQ<char, LOCAL_LOG_BUFFER_SIZE> m_ethLogQ;

int logChar(char c) {
    m_logQ.put(c);
    m_ethLogQ.put(c);
    return c;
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

}

void updateApp() {
    Sliceable::sliceAll();
}

// This callback gets triggered if the LWIP SNTP stack is initialized 
void sntp_time_callback(uint32_t sec) {
    updateRtcTimeSec(sec);
}