#include "AppInterface.h"
#include "PacketDecoder.h"
#include "YRShellSTM.h"
#include "S2LPInterface.h"
#include "MultiplexerQ.h"
#include "Ethernet.h"

#include <utility/BufferedSerial.h>
#include <utility/DebugLog.h>


#include "main.h"

#define LOCAL_LOG_BUFFER_SIZE 8192

YRShellSTM m_shell;
MultiplexerQ serialMux;
Ethernet m_ethernet;
PacketDecoder m_packetDecoder;
S2LPInterface m_radio;

CircularQ<char, LOCAL_LOG_BUFFER_SIZE> m_logQ;
DebugLog dlog;


int logChar(char c) {
    m_logQ.put(c);
    m_ethernet.put(c);
    return c;
}


void initializeApp() {
    BSerial3.begin(115200);
    BSerial3.init(*serialMux.getInQ(), *serialMux.getOutQ());

    serialMux.init();
    serialMux.set(0, nullptr, &m_logQ);
    serialMux.set(1, &m_shell.getInq(), &m_shell.getOutq());
    m_shell.init();
    m_shell.setS2LPInterface(&m_radio);
    m_ethernet.init();
    m_packetDecoder.init();
    m_radio.init();

}

void updateApp() {
    Sliceable::sliceAll();
}