#ifndef CONFIG_MGR_H_
#define CONFIG_MGR_H_

#include <stdint.h>
#include <stdbool.h>

class ConfigMgr {
private:
    typedef struct {
        uint8_t version;
        uint32_t bootCount;
        uint16_t loggerIpPort;
        uint16_t shellIpPort;
        uint32_t uploadIpAddr;
        uint16_t uploadIpPort;
        int16_t radioRssiThreshold;

        // Needs to be padded out to 4 byte boundary
    } configuration_t;

    configuration_t m_config;

    ConfigMgr();
    void upgrade();
    void reset();

public:
    static ConfigMgr& getInstance();

    // Singleton only, so remove copy constructor and copy assignment
    ConfigMgr(const ConfigMgr&) = delete;
    ConfigMgr& operator=(const ConfigMgr&) = delete;

    void load();
    bool store();

    void setLoggerIpPort(uint16_t port) { m_config.loggerIpPort = port; store(); }
    void setShellIpPort(uint16_t port) { m_config.shellIpPort = port; store(); }
    void setUploadIpAddr(uint32_t addr) { m_config.uploadIpAddr = addr; store(); }
    void setUploadIpPort(uint16_t port) { m_config.uploadIpPort = port; store(); }
    void setRadioRSSIThreshold(int16_t threshold) { m_config.radioRssiThreshold = threshold; store(); }

    uint16_t loggerIpPort() { return m_config.loggerIpPort; }
    uint16_t shellIpPort() { return m_config.shellIpPort; }
    uint32_t uploadIpAddr() { return m_config.uploadIpAddr; }
    uint16_t uploadIpPort() { return m_config.uploadIpPort; }
    int16_t radioRssiThreshold() { return m_config.radioRssiThreshold; }
};

#endif //CONFIG_MGR_H_