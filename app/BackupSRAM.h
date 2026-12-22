#ifndef BACKUP_SRAM_H_
#define BACKUP_SRAM_H_

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

void enableBackupSram(void);
bool readBackupSram(void *data, uint32_t len);
bool writeBackupSram(void *data, uint32_t len);
void clearBackupSram(uint32_t len);

#ifdef __cplusplus
}
#endif

#endif // BACKUP_SRAM_H_