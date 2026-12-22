#ifndef CONFIG_MGR_H_
#define CONFIG_MGR_H_

#include <stdint.h>
#include <stdbool.h>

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

class ConfigMgr {
private:
    configuration_t m_config;

    ConfigMgr();
    void upgrade();

public:
    static ConfigMgr& getInstance();

    // Singleton only, so remove copy constructor and copy assignment
    ConfigMgr(const ConfigMgr&) = delete;
    ConfigMgr& operator=(const ConfigMgr&) = delete;

    void load();
    bool store();
};

#endif //CONFIG_MGR_H_