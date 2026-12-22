#include "UploadDataClient.h"
#include "SimpleLogger.h"

// ESP / C Libraries
#include <string.h>
#include <lwip/tcp.h>
#include <lwip/ip4_addr.h>

static err_t client_connected(void *arg, struct tcp_pcb *tpcb, err_t err);
static void client_error(void *arg, err_t err);

err_t client_connected(void *arg, struct tcp_pcb *tpcb, err_t err) {
    if(arg) {
        return ((UploadDataClient *) arg)->clientConnected(tpcb, err);
    }
    return ERR_OK;
}
void client_error(void *arg, err_t err) {
    LOG_WARNING("Client error: %i", err);
}

typedef enum {
  STATE_STARTUP         = 0,
  STATE_RESET           = 1,
  STATE_IDLE            = 2,
  STATE_CONNECTING      = 3,
  STATE_CONNECTED       = 4,
  STATE_DISCONNECTING   = 5,
  STATE_SEND_FILE       = 6,
} ClientStates_t;

UploadDataClient::UploadDataClient() :
    m_connected(false),
    m_ip32(0),
    m_port(0),
    m_state(STATE_STARTUP),
    m_internalDataIndex(0),
    m_currentUpload(nullptr),
    m_pclient(nullptr),
    m_hostIp("")
{
    m_holdOffTimer.setInterval(2000);
}

UploadDataClient::~UploadDataClient() {
}

void UploadDataClient::init() {
}
void UploadDataClient::setTargetIp(const char *ip) {
    ip_addr_t remote_ip;
    if(!ipaddr_aton(ip, &remote_ip)) {
        LOG_WARNING("Failed to parse remote IP, '%s'", ip);
        return;
    }
    m_ip32 = remote_ip.addr;
}
void UploadDataClient::setTargetIp32(uint32_t ip) {
    m_ip32 = ip;
}
void UploadDataClient::setTargetPort(unsigned port) {
    m_port = port;
}
bool UploadDataClient::busy() {
    return m_state != STATE_IDLE;
}
void UploadDataClient::changeState( uint8_t newState) {
    LOG_TRACE("Change state from %u to %u", m_state, newState);
    m_state = newState;
}
void UploadDataClient::sendHeader() {
    if(m_pclient) {
        snprintf(m_headerBuf, MAX_HEADER_BUF_SIZE, "POST %s HTTP/1.1\r\nHost: %s:%u\r\nContent-type: application/json\r\nContent-Length: %u\r\n\r\n",
                m_currentUpload->route, m_hostIp, m_port, m_currentUpload->len);
        tcp_write(m_pclient, m_headerBuf, strlen(m_headerBuf), TCP_WRITE_FLAG_COPY);
    }
}
int32_t UploadDataClient::socketConnect() {
    m_pclient = tcp_new_ip_type(IPADDR_TYPE_V4);
    if(!m_pclient) {
        LOG_WARNING("Unable to create tcp client");
        return -1;
    }

    ip_addr_t remote_ip = {m_ip32};
    tcp_arg(m_pclient, (void *) this);
    tcp_err(m_pclient, client_error);
    err_t err = tcp_connect(m_pclient, &remote_ip, m_port, client_connected);
    if (err != ERR_OK) {
        LOG_WARNING("Failed to connect, err %i", err);
        tcp_abort(m_pclient);
    }
    LOG_TRACE("Connection started");
    return 0;
}
void UploadDataClient::slice() {
    switch( m_state) {
        case STATE_STARTUP:
            if(m_ip32 != 0 && m_port != 0) {
                changeState( STATE_IDLE);
            }
        break;
        case STATE_IDLE:
            if(m_dataUploadQ.valueAvailable(1) && m_holdOffTimer.hasIntervalElapsed()) {
                m_connectStartTime = HW_getMicros();
                int32_t ret = socketConnect();
                if(ret != 0) {
                    LOG_WARNING("Failed to start connect: error %d", ret);
                } else {
                    m_connectTimer = HW_getMillis();
                    changeState( STATE_CONNECTING);
                }
            }
        break;
        case STATE_CONNECTING:
        {
            if(m_connected) {
                m_currentUpload = m_dataUploadQ.get();
                changeState( STATE_CONNECTED);
            } else {
                // Timeout occurred
                if(HW_getMillis() > (m_connectTimer + 2000)) {
                    m_holdOffTimer.setInterval(2000);
                    LOG_WARNING("Timeoud when connecting");
                    changeState( STATE_DISCONNECTING);
                }
            }
        }
        break;
        case STATE_CONNECTED:
            m_startTime = HW_getMicros();
            sendHeader();
            changeState( STATE_SEND_FILE);
        break;
        case STATE_SEND_FILE:
            tcp_write(m_pclient, m_currentUpload->json, m_currentUpload->len, TCP_WRITE_FLAG_COPY);
            tcp_write(m_pclient,  "\r\n", 2, TCP_WRITE_FLAG_COPY);
            m_currentUpload->inUse =false;
            {
                uint32_t elapsed = HW_getMicros() - m_startTime;
                LOG_INFO("Uploaded %lu bytes in %lu us", m_currentUpload->len, elapsed);
                m_startTime = HW_getMicros();
            }
            if(m_dataUploadQ.valueAvailable(1)) {
                m_currentUpload = m_dataUploadQ.get();
                changeState(STATE_CONNECTED);
            } else {
                m_currentUpload = nullptr;
                changeState(STATE_DISCONNECTING);
            }
        break;
        case STATE_DISCONNECTING:
        {
            tcp_arg(m_pclient, NULL);
            tcp_err(m_pclient, NULL);
            if(tcp_close(m_pclient) != ERR_OK) {
                LOG_WARNING("Failed to close client");
            }
            m_pclient = nullptr;
            m_connected = false;
            uint32_t elapsed = HW_getMicros() - m_connectStartTime;
            LOG_INFO("Upload connection maintained for %lu us", elapsed);
            m_holdOffTimer.setInterval(2000);
            changeState( STATE_IDLE);
        }
        break;
    }
}
void UploadDataClient::updateConnectionStatus(bool connected, const char *hostIp) {
    // TODO: Handle connected flag
    strncpy(m_hostIp, hostIp, UDC_IP_LEN);
}
err_t UploadDataClient::clientConnected(struct tcp_pcb *tpcb, err_t err) {
    m_connected = true;
    return ERR_OK;
}
dataUpload2_t* UploadDataClient::getUpload() {
    if(m_internalData[m_internalDataIndex].inUse) {
        return nullptr;
    }
    dataUpload2_t* ret = &m_internalData[m_internalDataIndex];
    LOG_TRACE("Upload slot %u", m_internalDataIndex);
    m_internalDataIndex++;
    if(m_internalDataIndex >= MAX_UP_QUEUE) {
        m_internalDataIndex = 0;
    }
    ret->inUse = true;
    return ret;
}
void UploadDataClient::addUpload(dataUpload2_t* data) {
    if(m_dataUploadQ.spaceAvailable(1)) {
        m_dataUploadQ.put(data);
    }
}