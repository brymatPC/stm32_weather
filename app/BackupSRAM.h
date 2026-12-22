#ifndef BACKUP_SRAM_H_
#define BACKUP_SRAM_H_

#include <stdint.h>
#include <stdbool.h>

// 4 KB on STM32F4
#define BACKUP_SRAM_LEN (4 * 1024)

#ifdef __cplusplus
extern "C" {
#endif

void enableBackupSram(void);
bool readBackupSram(uint32_t start, void *data, uint32_t len);
bool writeBackupSram(uint32_t start, void *data, uint32_t len);
void clearBackupSram(uint32_t len);
uint32_t calcBackupSramCRC(uint32_t start, uint32_t len);

#ifdef __cplusplus
}
#endif

#endif // BACKUP_SRAM_H_