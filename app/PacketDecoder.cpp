#include "PacketDecoder.h"
#include "SimpleLogger.h"
#include "RealTimeClock.h"

#include <stdio.h>

PacketDecoder::PacketDecoder(UploadDataClient& uploadClient) :
    m_uploadClient(uploadClient),
    m_initialized(false)
{
    m_timer.setInterval(2000);

    for(int i=0; i < NUM_DEVICES; i++) {
        m_deviceStats[i] = {0};
        m_deviceStats[i].minRssi = INT32_MAX;
        m_deviceStats[i].maxRssi = INT32_MIN;
    }
}

PacketDecoder::~PacketDecoder() {

}


int PacketDecoder::calcChecksum(uint8_t *buf, uint8_t len) {
    int sum = 0;
    for(int i=0; i < len; i++) {
        sum += buf[i];
    }
    return (sum & 0xFF);
}

void PacketDecoder::init() {

    strncpy(m_deviceRoutes[WH24], "/ism/wh24", ISM_MAX_ROUTE_LEN);
    strncpy(m_deviceRoutes[WH51], "/ism/wh51", ISM_MAX_ROUTE_LEN);
    strncpy(m_deviceRoutes[WH45], "/ism/wh45", ISM_MAX_ROUTE_LEN);
    strncpy(m_deviceRoutes[WH0290], "/ism/wh290", ISM_MAX_ROUTE_LEN);
    strncpy(m_deviceRoutes[WH32B], "/ism/wh32b", ISM_MAX_ROUTE_LEN);
    strncpy(m_deviceRoutes[WH31E], "/ism/wh31e", ISM_MAX_ROUTE_LEN);
    strncpy(m_deviceRoutes[WN34], "/ism/wn34", ISM_MAX_ROUTE_LEN);

    m_initialized = true;
}

void PacketDecoder::slice() {
}

void PacketDecoder::parse(uint8_t *buf, uint16_t len, int rssi) {
    // printf("%u - FifoRx {%u} {%d}: ", HAL_GetTick(), m_numFifoBytes, rssi);
    // for(int i=0; i < m_numFifoBytes; i++) {
    //     printf("%02X ", m_fifoBuf[i]);
    // }
    // printf("\r\n");
    if(len < 6) {
        LOG_WARNING("Packet too short to parse");
        return;
    }

    uint8_t family = buf[0];
    int ret = ParseErrors::PE_UNKNOWN_DEVICE;
    Devices device = Devices::WH24;

    switch(family) {
    case 0x24: ret = decodeWH24(buf, len, rssi);   device = Devices::WH24;   break;
    case 0x30: ret = decodeWH31E(buf, len, rssi);  device = Devices::WH31E;  break;
    case 0x34: ret = decodeWN34(buf, len, rssi);   device = Devices::WN34;   break;
    case 0x42: ret = decodeWH0290(buf, len, rssi); device = Devices::WH0290; break;
    case 0x45: ret = decodeWH45(buf, len, rssi);   device = Devices::WH45;   break;
    case 0x51: ret = decodeWH51(buf, len, rssi);   device = Devices::WH51;   break;
    default:
        // WH32B only uses top 4 bits for family
        if((family & 0xF0) == 0xE0) {
            ret = decodeWH32B(buf, len, rssi);
            device = Devices::WH32B;
        } else{
            LOG_WARNING("Unrecognized family code: 0x%02X", family);
        }
        break;
    }
    if(ret == ParseErrors::PE_OK) {
        updateStats(device, rssi);
    } else if(ret == ParseErrors::PE_BAD_CRC) {
        m_deviceStats[device].numCrcFailures++;
    }
    //printf("\r\n");
}

void PacketDecoder::getDeviceName(char *buf, Devices device) {
    switch(device) {
        case WH24:   sprintf(buf, "WH24  "); break;
        case WH31E:  sprintf(buf, "WH31E "); break;
        case WH32B:  sprintf(buf, "WH32B "); break;
        case WN34:   sprintf(buf, "WN34  "); break;
        case WH45:   sprintf(buf, "WH45  "); break;
        case WH51:   sprintf(buf, "WH51  "); break;
        case WH0290: sprintf(buf, "WH0290"); break;
        default:     sprintf(buf, "UNKWN "); break;
    }
}

void PacketDecoder::updateStats(Devices device, int rssi) {
    deviceStats_t *pstats = &m_deviceStats[device];
    pstats->numPackets++;
    if(rssi > pstats->maxRssi) {
        pstats->maxRssi = rssi;
    }
    if(rssi < pstats->minRssi) {
        pstats->minRssi = rssi;
    }
    pstats->rssi[pstats->rssiIndex] = rssi;
    pstats->rssiIndex++;
    if(pstats->rssiIndex >= MAX_NUM_DEVICE_RSSI) {
        pstats->rssiIndex = 0;
        pstats->rssiFull = true;
    }
}

void PacketDecoder::dumpStats() {
    char devName[16];
    for(int i=0; i < NUM_DEVICES; i++) {
        getDeviceName(devName, (Devices) i);
        if(m_deviceStats[i].numPackets == 0) {
            LOG_INFO("Device %s: no packets rx", devName);
            continue;
        }
        int numValues = MAX_NUM_DEVICE_RSSI;
        if(!m_deviceStats[i].rssiFull) {
            numValues = m_deviceStats[i].rssiIndex;
        }
        int sumRssi = 0;
        for(int j=0; j < numValues; j++) {
            sumRssi += m_deviceStats[i].rssi[j];
        }
        float aveRssi = ((float) sumRssi) / ((float) numValues);
        LOG_INFO("Device %s: Num %u, Ave %.2f, Min %d, Max %d, NumBadCRC %u", devName, m_deviceStats[i].numPackets, aveRssi, m_deviceStats[i].minRssi, m_deviceStats[i].maxRssi, m_deviceStats[i].numCrcFailures);
    }
}

// WH32B - Temperature, Humidity and Pressure Sensor
// Format: MI IT TT HH PP PP CC XX
// - M: 4 bit Model code, 0xd: old model, 0xe: new model.
// - I: 8 bit Sensor ID (based on 2 different sensors). Does not change at battery change.
// - B: 1 bit low battery indicator
// - F: 1 bit invalid reading indicator
// - T: 10 bit Temperature (+40*10), top two bits are flags
// - H: 8 bit Humidity
// - P: 16 bit Pressure (*10)
// - C: 8 bit Checksum of previous 6 bytes (binary sum truncated to 8 bit)
// - X: 8 bit Bitsum (XOR) of the 6 data bytes (high and low nibble exchanged)
// Example: FifoRx {16} {-93}: E5 22 74 3A 27 16 F2
// WH32B - id 0x52, Temp: 628, Hum: 58, Pre: 10006, Chk: 0xF2, Clc: 0xF2
int PacketDecoder::decodeWH32B(uint8_t *buf, uint8_t len, int rssi) {
    ParseErrors ret = PE_OK;
    if(len < 7) {
        LOG_WARNING("WH32B - can't decode need at least 7 bytes, have %u", len);
        return ParseErrors::PE_WRONG_LENGTH;
    }

    //uint8_t family = (buf[0] & 0xF0) >> 4;
    uint8_t id = (buf[0] & 0x0F) << 4;
    id |= (buf[1] & 0xF0) >> 4;
    bool lowBattery = ((buf[1] & 0x80) != 0);
    // bool invalidReading = ((buf[1] & 0x40) != 0);
    uint16_t temperature = (buf[1] & 0x0F) << 8;
    temperature |= buf[2];
    uint8_t humidity = buf[3];
    uint16_t pressure = (buf[4] << 8);
    pressure |= buf[5];
    uint8_t checksum = buf[6];
    int calc = calcChecksum(buf, 6);

    float tempF = (((float) temperature) / 10.0f) - 40.0f;
    float presF = ((float) pressure) / 10.0f;

    if(checksum != calc) {
        LOG_TRACE("WH32B - Invalid checksum - rx 0x%02X, calc 0x%02X", checksum, calc);
        ret = ParseErrors::PE_BAD_CRC;
    } else {
        LOG_INFO("WH32B - id 0x%02X, Temp: %.1f, Hum: %u, Pre: %.1f, rssi: %d", id, tempF, humidity, presF, rssi);
        dataUpload2_t* upload = m_uploadClient.getUpload();
        if(upload) {
            getRtc(m_timestamp, 64);
            float batF = 1.5f;
            if(lowBattery) {
                batF = 1.2f;
            }
            // {"time" : "2026-02-15T15:41:15Z", "id":82, "bat" : 1, "temp" : 22.5, "hum" : 47, "pres" : 1009.500, "rssi" : -23.0}
            snprintf((char*)upload->json, ISM_MAX_JSON_LEN, "{\"time\":\"%s\",\"id\":%u,\"bat\":%.1f,\"temp\":%.1f,\"hum\":%.1f,\"pres\":%.1f,\"rssi\":%.1f}",
                m_timestamp, id, batF, tempF, (float) humidity, presF, (float) rssi);
            upload->len = strlen((char*)upload->json);
            strncpy((char*)upload->route, m_deviceRoutes[WH32B], MAX_UP_ROUTE_LEN);
            m_uploadClient.addUpload(upload);
        }
    }
    return ret;
}

// WH45 - Indoor Air Quality
// Format:  YY II II II 0T TT HH Bp pp BP PP CC CC XX AA
// - Y: 8 bit fixed sensor type 0x45
// - I: 24 bit device ID
// - T: 11 bit temperature, offset 40, scale 10
// - H: 8 bit humidity
// - B: 1 bit MSB of battery bars out of 5 (a value of 6 indicates external power via USB)
// - p: 14 bit PM2.5 reading in ug/m3 * 10
// - B: 2 bits LSBs of battery bars out of 5
// - P: 14 bit PM10 reading in ug/m3 * 10
// - C: 16 bit CO2 reading in ppm
// - X: 8 bit CRC
// - A: 8 bit checksum
// Example: 45 00 44 99 82 6E 3C 40 1E 80 39 06 0F 7D F7 60
//          45 00 44 99 82 70 3D 40 16 80 23 06 FA 5E A8 60
// id 0x4499, Temp: 22.2, Hum: 60, PM2.5: 3.0, PM10.0: 5.7, CO2: 1551 ppm, Chk: 0xF7
int PacketDecoder::decodeWH45(uint8_t *buf, uint8_t len, int rssi) {
    ParseErrors ret = PE_OK;
    if(len < 15) {
        LOG_WARNING("WH45 - can't decode need at least 15 bytes, have %u", len);
        return ParseErrors::PE_WRONG_LENGTH;
    }

    //uint8_t family = buf[0];
    uint32_t id = buf[1] << 16;
    id |= buf[2] << 8;
    id |= buf[3];
    uint16_t temperature = (buf[4] & 0x07) << 8;
    temperature |= buf[5];
    uint8_t humidity = buf[6];
    uint8_t battery = (buf[7]&0x40) >> 4;
    uint8_t pm25 = (buf[7]&0x3F) << 8;
    pm25 |= buf[8];
    battery |= (buf[9]&0xC0) >> 6;
    uint8_t pm10 = (buf[9]&0x3F) << 8;
    pm10 |= buf[10];
    uint16_t co2 = buf[11] << 8;
    co2 |= buf[12];
    // buf[13] unused
    uint8_t checksum = buf[14];
    int calc = calcChecksum(buf, 14);
    float tempF = (((float) temperature) / 10.0f) - 40.0f;
    float pm25f = ((float) pm25) / 10.0f;
    float pm10f = ((float) pm10) / 10.0f;

    if(checksum != calc) {
        LOG_TRACE("WH45 - Invalid checksum - rx 0x%02X, calc 0x%02X", checksum, calc);
        ret = ParseErrors::PE_BAD_CRC;
    } else {
        LOG_INFO("WH45 - id 0x%02X, Temp: %.1f, Hum: %u, PM2.5: %.1f, PM10.0: %.1f, CO2: %u ppm, extPow: %u, bat: 0x%02X, rssi: %d",
                    id, tempF, humidity, pm25f, pm10f, co2, (battery == 0x06), battery, rssi);
        dataUpload2_t* upload = m_uploadClient.getUpload();
        if(upload) {
            getRtc(m_timestamp, 64);
            float batF = 1.5f;
            if(battery != 0x06) {
                switch(battery) {
                    case 0x05: batF=1.5f; break;
                    case 0x04: batF=1.4f; break;
                    case 0x03: batF=1.3f; break;
                    case 0x02: batF=1.2f; break;
                    case 0x01: batF=1.1f; break;
                    case 0x00: batF=1.0f; break;
                    default: batF=1.5f; break;
                }
            }
            // {"time" : "2026-02-15T15:42:10Z", "id" : 17561, "bat" : 1.5, "temp" : 21.000, "hum" : 54, "pm25" : 1.7, "pm10" : 2.5, "co2" : 633.0, "extPow" : 1, "rssi" : -25.2}
            snprintf((char*)upload->json, ISM_MAX_JSON_LEN, "{\"time\":\"%s\",\"id\":%u,\"bat\":%.1f,\"temp\":%.1f,\"hum\":%.1f,\"pm25\":%.1f,\"pm10\":%.1f,\"co2\":%.1f,\"extPow\":%u,\"rssi\":%.1f}",
                m_timestamp, id, batF, tempF, (float) humidity, pm25f, pm10f, (float) co2, (battery == 0x06), (float) rssi);
            upload->len = strlen((char*)upload->json);
            strncpy((char*)upload->route, m_deviceRoutes[WH45], MAX_UP_ROUTE_LEN);
            m_uploadClient.addUpload(upload);
        }
    }
    return ret;
}

// WH31E - Temperature and Humidity
// Format:  YY II CT TT HH XX AA ?? ?? ?? ??
// - Y is a fixed Type Code of 0x30
// - I is a device ID
// - C is 6 bits Channel number (3 bits) and flags: "1CCC0B"
// - T is 10 bits Temperature in C, scaled by 10, offset 400
// - H is Humidity
// - X is CRC-8, poly 0x31, init 0x00
// - A is SUM-8
int PacketDecoder::decodeWH31E(uint8_t *buf, uint8_t len, int rssi) {
    ParseErrors ret = PE_OK;
    if(len < 7) {
        LOG_WARNING("WH31E - can't decode need at least 7 bytes, have %u", len);
        return ParseErrors::PE_WRONG_LENGTH;
    }

    //uint8_t family = buf[0];
    uint32_t id = buf[1];
    bool lowBattery = ((buf[2] & 0x04) != 0);
    uint16_t temperature = (buf[2] & 0x03) << 8;
    temperature |= buf[3];
    uint8_t humidity = buf[4];
    // buf[5] unused
    uint8_t checksum = buf[6];
    int calc = calcChecksum(buf, 6);

    float tempF = (((float) temperature) / 10.0f) - 40.0f;

    if(checksum != calc) {
        LOG_TRACE("WH31E - Invalid checksum - rx 0x%02X, calc 0x%02X", checksum, calc);
        ret = ParseErrors::PE_BAD_CRC;
    } else {
        LOG_INFO("WH31E - id 0x%02X, Temp: %.1f, Hum: %u, rssi: %d", id, tempF, humidity, rssi);
        dataUpload2_t* upload = m_uploadClient.getUpload();
        if(upload) {
            getRtc(m_timestamp, 64);
            float batF = 1.5f;
            if(lowBattery) {
                batF = 1.2f;
            }
            // {"time" : "2026-02-16T11:28:54Z", "id" : 186, "bat" : 1.5, "temp" : 9.100, "hum" : 87, "rssi" : -23.1}
            snprintf((char*)upload->json, ISM_MAX_JSON_LEN, "{\"time\":\"%s\",\"id\":%u,\"bat\":%.1f,\"temp\":%.1f,\"hum\":%.1f,\"rssi\":%.1f}",
                m_timestamp, id, batF, tempF, (float) humidity, (float) rssi);
            upload->len = strlen((char*)upload->json);
            strncpy((char*)upload->route, m_deviceRoutes[WH31E], MAX_UP_ROUTE_LEN);
            m_uploadClient.addUpload(upload);
        }
    }
    return ret;
}

// WH51 - Moisture Sensor
// Format: FF II II II TB YY MM ZA AA XX XX XX CC SS
// - FF:       Family code 0x51 (ECOWITT/FineOffset WH51)
// - IIIIII:   ID (3 bytes)
// - T:        Transmission period boost: highest 3 bits set to 111 on moisture change and decremented each transmission;
// -           if T = 0 period is 70 sec, if T > 0 period is 10 sec
// - B:        Battery voltage: lowest 5 bits are battery voltage * 10 (e.g. 0x0c = 12 = 1.2V). Transmitter works down to 0.7V (0x07)
// - YY:       ? Fixed: 0x7f
// - MM:       Moisture percentage 0%-100% (0x00-0x64) MM = (AD - 70) / (450 - 70)
// - Z:        ? Fixed: leftmost 7 bit 1111 100
// - AAA:      9 bit AD value MSB byte[07] & 0x01, LSB byte[08]
// - XXXXXX:   ? Fixed: 0xff 0xff 0xff
// - CC:       CRC of the preceding 12 bytes (Polynomial 0x31, Initial value 0x00, Input not reflected, Result not reflected)
// - SS:       Sum of the preceding 13 bytes % 256
//
// Example: 51 C0 D9 C7 0C 7F 02 F8 AD FF FF FF 0E EE
// WH51 - id 0xC0D9C7, Mois: 2, Chk: 0x0E, Clc: 0xE0
int PacketDecoder::decodeWH51(uint8_t *buf, uint8_t len, int rssi) {
    ParseErrors ret = PE_OK;
    if(len < 14) {
        LOG_WARNING("WH51 - can't decode need at least 14 bytes, have %u", len);
        return ParseErrors::PE_WRONG_LENGTH;
    }

    //uint8_t family = buf[0];
    uint32_t id = buf[1] << 16;
    id |= buf[2] << 8;
    id |= buf[3];
    uint8_t batteryV = (buf[4]&0x1F);
    // buf[5] unused
    uint8_t moisture = buf[6];
    // buf[7] unused
    // buf[8] unused
    // buf[9] unused
    // buf[10] unused
    // buf[11] unused
    // buf[12] unused
    uint8_t checksum = buf[13];
    int calc = calcChecksum(buf, 13);
    float batF = ((float) batteryV) / 10.0f;
    if(checksum != calc) {
        LOG_TRACE("WH51 - Invalid checksum - rx 0x%02X, calc 0x%02X", checksum, calc);
        ret = ParseErrors::PE_BAD_CRC;
    } else {
        LOG_INFO("WH51 - id 0x%04X, Mois: %u %%, Bat: %.1f, rssi: %d", id, moisture, batF, rssi);
        dataUpload2_t* upload = m_uploadClient.getUpload();
        if(upload) {
            getRtc(m_timestamp, 64);
            // {"time" : "2026-02-16T11:16:03Z", "id" : c0d9c7, "bat" : 0.667, "mois" : 29, "rssi" : -25.2}
            snprintf((char*)upload->json, ISM_MAX_JSON_LEN, "{\"time\":\"%s\",\"id\":%u,\"bat\":%.1f,\"mois\":%u,\"rssi\":%.1f}",
                m_timestamp, id, batF, moisture, (float) rssi);
            upload->len = strlen((char*)upload->json);
            strncpy((char*)upload->route, m_deviceRoutes[WH51], MAX_UP_ROUTE_LEN);
            m_uploadClient.addUpload(upload);
        }
    }
    return ret;
}

// WN34 - Temperature
// Format:   YY II II II ST TT BB XX AA ZZ ZZ
// - Y:{8}  fixed sensor type 0x34
// - I:{24} device ID
// - S:{4}  sub type, 0 = WN34L, 0x4 = WN34D
// - T:{12} temperature, offset 40 (except WN34D), scale 10
// - B:{7}  battery level (unit of 20 mV)
// - X:{8}  bit CRC
// - A:{8}  bit checksum
// - Z:{13} trail byte, not used.
// Example: 34 00 BC DE 02 57 47 12 80 03 1E 43 33 1D FA 3F
// WN34 - id 48350, Temp: 19.9, Bat: 1.42
int PacketDecoder::decodeWN34(uint8_t *buf, uint8_t len, int rssi) {
    ParseErrors ret = PE_OK;
    if(len < 9) {
        LOG_WARNING("WHN34 - can't decode need at least 9 bytes, have %u", len);
        return ParseErrors::PE_WRONG_LENGTH;
    }

    //uint8_t family = buf[0];
    uint32_t id = buf[1] << 16;
    id |= buf[2] << 8;
    id |= buf[3];
    uint16_t temperature = (buf[4] & 0x0F) << 8;
    temperature |= buf[5];
    uint8_t battery = buf[6];
    // buf[7] unused
    uint8_t checksum = buf[8];
    int calc = calcChecksum(buf, 8);

    float tempF = (((float) temperature) / 10.0f) - 40.0f;
    float batF = ((float) battery) * 0.02f;

    if(checksum != calc) {
        LOG_TRACE("WN34 - Invalid checksum - rx 0x%02X, calc 0x%02X", checksum, calc);
        ret = ParseErrors::PE_BAD_CRC;
    } else {
        LOG_INFO("WN34 - id %u, Temp: %.1f, Bat: %.2f, rssi: %d", id, tempF, batF, rssi);
        dataUpload2_t* upload = m_uploadClient.getUpload();
        if(upload) {
            getRtc(m_timestamp, 64);
            // {"time":"2026-09-30T17:21:19Z","id":48350,"bat":1.0,"temp":19.8,"rssi":-12.1}
            snprintf((char*)upload->json, ISM_MAX_JSON_LEN, "{\"time\":\"%s\",\"id\":%u,\"bat\":%.1f,\"temp\":%.1f,\"rssi\":%.1f}",
                m_timestamp, id, batF, tempF, (float) rssi);
            upload->len = strlen((char*)upload->json);
            strncpy((char*)upload->route, m_deviceRoutes[WN34], MAX_UP_ROUTE_LEN);
            m_uploadClient.addUpload(upload);
        }
    }
    return ret;
}

// WH24 - Outdoor Weather Station
// Format: FF II DD VT TT HH WW GG RR RR UU UU LL LL LL CC BB
// - F: 8 bit Family Code, fixed 0x24
// - I: 8 bit Sensor ID, set on battery change
// - D: 8 bit Wind direction
// - V: 4 bit Various bits, D11S, wind dir 8th bit, wind speed 8th bit
// - B: 1 bit low battery indicator
// - T: 11 bit Temperature (+40*10), top bit is low battery flag
// - H: 8 bit Humidity
// - W: 8 bit Wind speed, factor is 1.12/8 for m/s
// - G: 8 bit Gust speed, factor is 1.12 for m/s
// - R: 16 bit rainfall tip counter (Each tip is 0.3 mm)
// - U: 16 bit UV value
// - L: 24 bit light value, *10 lux
// - C: 8 bit CRC checksum of the 15 data bytes
// - B: 8 bit Bitsum (sum without carry, XOR) of the 16 data bytes
int PacketDecoder::decodeWH24(uint8_t *buf, uint8_t len, int rssi) {
    ParseErrors ret = PE_OK;
    if(len < 17) {
        LOG_WARNING("WH24 - can't decode need at least 17 bytes, have %u", len);
        return ParseErrors::PE_WRONG_LENGTH;
    }

    //uint8_t family = buf[0];
    uint8_t id = buf[1];
    //uint8_t windDir = buf[2];
    //uint8_t flags = (buf[3] & 0xF8);
    bool lowBattery = ((buf[3] & 0x80) != 0);
    uint16_t temperature = (buf[3] & 0x07) << 8;
    temperature |= buf[4];
    uint8_t humidity = buf[5];
    //uint8_t windSpeed = buf[6];
    //uint8_t gustSpeed = buf[7];
    uint16_t rainfall = buf[8] << 8;
    rainfall |= buf[9];
    uint16_t uv = buf[10] << 8;
    uv |= buf[11];
    uint32_t light = buf[12] << 16;
    light |= buf[13] << 8;
    light |= buf[14];
    // buf[15] unused
    uint8_t checksum = buf[16];
    int calc = calcChecksum(buf, 16);
    float tempF = (((float) temperature) / 10.0f) - 40.0f;
    float rainfallMm = ((float) rainfall) * 0.3f;
    float lightLux = ((float) light) / 10.0f;
    if(checksum != calc) {
        LOG_TRACE("WH24 - Invalid checksum - rx 0x%02X, calc 0x%02X", checksum, calc);
        ret = ParseErrors::PE_BAD_CRC;
    } else {
        LOG_INFO("WH24 - id 0x%04X, Temp: %.1f, hum: %u, rainfail: %.2f, uv: %u, light %.1f lux, lowBat: %u, rssi: %d", id, tempF, humidity, rainfallMm, uv, lightLux, lowBattery, rssi);

        dataUpload2_t* upload = m_uploadClient.getUpload();
        if(upload) {
            getRtc(m_timestamp, 64);
            float batF = 1.5f;
            if(lowBattery) {
                batF = 1.2f;
            }
            // {"time" : "2026-02-15T15:44:04Z", "id" : 64, "bat" : 1, "temp" : 5.5, "hum" : 81, "wind_dir_deg" : 159, "wind_avg_m_s" : 0.420, "wind_max_m_s" : 1.120, "rain_mm" : 459.3, "light_lux" : 9889.000, "rssi" : -30.1}
            snprintf((char*)upload->json, ISM_MAX_JSON_LEN, "{\"time\":\"%s\",\"id\":%u,\"bat\":%.1f,\"temp\":%.1f,\"hum\":%.1f,\"wind_dir_deg\":%.1f,\"wind_avg_m_s\":%.1f,\"wind_max_m_s\":%.1f,\"rain_mm\":%.1f,\"light_lux\":%.1f,\"rssi\":%.1f}",
                m_timestamp, id, batF, tempF, (float) humidity, 0.0f, 0.0f, 0.0f, rainfallMm, lightLux, (float) rssi);
            upload->len = strlen((char*)upload->json);
            strncpy((char*)upload->route, m_deviceRoutes[WH24], MAX_UP_ROUTE_LEN);
            m_uploadClient.addUpload(upload);
        }
    }
    return ret;
}

// WH0290 - Outdoor Air Quality
// Format: FF DD ?P PP ?A AA CC BB
// - F: 8 bit Family Code?
// - D: 8 bit device id (corresponds to sticker on device in hex)
// - ?: 1 bit?
// - b: 1 bit MSB of battery bars out of 5
// - P: 14 bit PM2.5 reading in ug/m3
// - b: 2 bits LSBs of battery bars out of 5
// - A: 14 bit PM10.0 reading in ug/m3
// - C: 8 bit CRC checksum of the previous 6 bytes
// - B: 8 bit Bitsum (sum without carry, XOR) of the previous 7 bytes
//
// Example: 42 CA 40 0A 00 0A E6 46
// WH0290 - id 0xCA, PM2.5: 10, PM10.0: 10, Chk: 0xE6, Clc: 0x60
int PacketDecoder::decodeWH0290(uint8_t *buf, uint8_t len, int rssi) {
    ParseErrors ret = PE_OK;
    if(len < 8) {
        LOG_WARNING("WH0290 - can't decode need at least 8 bytes, have %u", len);
        return ParseErrors::PE_WRONG_LENGTH;
    }

    //uint8_t family = buf[0];
    uint8_t id = buf[1];
    uint8_t battery = (buf[2]&0x40) >> 4;
    uint8_t pm25 = (buf[2]&0x3F) << 8;
    pm25 |= buf[3];
    battery |= (buf[4]&0xC0) >> 6;
    uint8_t pm10 = (buf[4]&0x3F) << 8;
    pm10 |= buf[5];
    // buf[6] unused
    uint8_t checksum = buf[7];
    int calc = calcChecksum(buf, 7);
    float pm25f = ((float) pm25) / 10.0f;
    float pm10f = ((float) pm10) / 10.0f;
    if(checksum != calc) {
        LOG_TRACE("WH0290 - Invalid checksum - rx 0x%02X, calc 0x%02X", checksum, calc);
        ret = ParseErrors::PE_BAD_CRC;
    } else {
        LOG_INFO("WH0290 - id 0x%02X, PM2.5: %.1f, PM10.0: %.1f, Bat: %u, rssi: %d", id, pm25f, pm10f, battery, rssi);
        dataUpload2_t* upload = m_uploadClient.getUpload();
        if(upload) {
            getRtc(m_timestamp, 64);
            float batF = 1.5f;
            switch(battery) {
                case 0x05: batF=1.5f; break;
                case 0x04: batF=1.4f; break;
                case 0x03: batF=1.3f; break;
                case 0x02: batF=1.2f; break;
                case 0x01: batF=1.1f; break;
                case 0x00: batF=1.0f; break;
                default: batF=1.5f; break;
            }
            // {"time" : "2026-02-15T15:43:54Z", "id" : 202, "bat" : 1.0, "pm25" : 1, "pm10" : 1, "rssi" : -27.2}
            snprintf((char*)upload->json, ISM_MAX_JSON_LEN, "{\"time\":\"%s\",\"id\":%u,\"bat\":%.1f,\"pm25\":%.1f,\"pm10\":%.1f,\"rssi\":%.1f}",
                m_timestamp, id, batF, pm25f, pm10f, (float) rssi);
            upload->len = strlen((char*)upload->json);
            strncpy((char*)upload->route, m_deviceRoutes[WH0290], MAX_UP_ROUTE_LEN);
            m_uploadClient.addUpload(upload);
        }
    }
    return ret;
}
