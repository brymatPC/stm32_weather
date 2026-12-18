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
    m_ip(""),
    m_port(0),
    m_state(STATE_STARTUP),
    m_pclient(nullptr),
    m_hostIp("")
{

}

UploadDataClient::~UploadDataClient() {
}

void UploadDataClient::init() {
}
void UploadDataClient::setTargetIp(const char *ip) {
    strncpy(m_ip, ip, UDC_IP_LEN);
}
void UploadDataClient::setTargetPort(unsigned port) {
    m_port = port;
}
bool UploadDataClient::busy() {
    return m_state != STATE_IDLE || m_sendRequest;
}
void UploadDataClient::changeState( uint8_t newState) {
    LOG_TRACE("Change state from %u to %u", m_state, newState);
    m_state = newState;
}
void UploadDataClient::sendHeader() {
    if(m_pclient) {
        snprintf(m_headerBuf, MAX_HEADER_BUF_SIZE, "POST %s HTTP/1.1\r\nHost: %s:%u\r\nContent-type: application/json\r\nContent-Length: %u\r\n\r\n",
                m_routeToSend, m_hostIp, m_port, m_fileLength);
        tcp_write(m_pclient, m_headerBuf, strlen(m_headerBuf), TCP_WRITE_FLAG_COPY);
    }
}
void UploadDataClient::sendFile(char *route, char *file, unsigned len) {
    LOG_TRACE("Uploading data to: '%s', len: %u", route, len);
    if(route != nullptr && file != nullptr && len > 0) {
        m_routeToSend = route;
        m_fileToSend = file;
        m_fileLength = len;
        m_sendRequest = true;
    }
}
int32_t UploadDataClient::socketConnect() {
    m_pclient = tcp_new_ip_type(IPADDR_TYPE_V4);
    if(!m_pclient) {
        LOG_WARNING("Unable to create tcp client");
        return -1;
    }

    ip_addr_t remote_ip;
    if(!ipaddr_aton(m_ip, &remote_ip)) {
        LOG_WARNING("Failed to parse remote IP, '%s'", m_ip);
        return -1;
    }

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
            if(m_ip[0] != '\0' && m_port != 0) {
                changeState( STATE_IDLE);
            }
        break;
        case STATE_IDLE:
            if(m_sendRequest) {
                m_sendRequest = false;
                m_startTime = HW_getMicros();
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
                changeState( STATE_CONNECTED);
            } else {
                // Timeout occurred
                if(HW_getMillis() > (m_connectTimer + 2000)) {
                    LOG_WARNING("Timeoud when connecting");
                    changeState( STATE_DISCONNECTING);
                }
            }
        }
        break;
        case STATE_CONNECTED:
            sendHeader();
            changeState( STATE_SEND_FILE);
        break;
        case STATE_SEND_FILE:
            tcp_write(m_pclient, m_fileToSend, m_fileLength, TCP_WRITE_FLAG_COPY);
            tcp_write(m_pclient,  "\r\n", 2, TCP_WRITE_FLAG_COPY);
            changeState( STATE_DISCONNECTING);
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
            uint32_t elapsed = HW_getMicros() - m_startTime;
            LOG_INFO("Uploaded %lu bytes in %lu us", m_fileLength, elapsed);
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