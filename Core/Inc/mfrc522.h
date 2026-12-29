#ifndef MFRC522_H
#define MFRC522_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*
 * Timeout SPI cho moi giao dich thanh ghi (ms).
 */
#ifndef MFRC522_SPI_TIMEOUT_MS
#define MFRC522_SPI_TIMEOUT_MS 20U
#endif

/*
 * Ho tro UID 4 byte (CL1), 7 byte (CL2) va 10 byte (CL3).
 */
#define MFRC522_MAX_UID_SIZE 10U

typedef struct
{
    uint8_t uid[MFRC522_MAX_UID_SIZE];
    uint8_t uid_size;
    uint8_t sak;
    bool valid;
} MFRC522_Card_t;

typedef enum
{
    MFRC522_ERR_NONE = 0,
    MFRC522_ERR_INVALID_PARAM,
    MFRC522_ERR_SPI,
    MFRC522_ERR_BAD_VERSION,
    MFRC522_ERR_NO_CARD,
    MFRC522_ERR_TIMEOUT,
    MFRC522_ERR_COLLISION,
    MFRC522_ERR_PROTOCOL,
    MFRC522_ERR_CRC,
    MFRC522_ERR_BCC,
    MFRC522_ERR_ZERO_UID
} MFRC522_Error_t;

/* API tuong thich nguoc voi project tham khao HeNhungIT4210_L5 */
bool MFRC522_Init(void);
bool MFRC522_CheckConnection(void);
bool MFRC522_IsCardPresent(void);
bool MFRC522_ReadCard(MFRC522_Card_t *card);
void MFRC522_Halt(void);

/* API bo sung phuc vu chan doan, xu ly rut nong va xac thuc UID */
uint8_t MFRC522_ReadVersion(void);
MFRC522_Error_t MFRC522_GetLastError(void);
HAL_StatusTypeDef MFRC522_GetLastHalStatus(void);
const char *MFRC522_ErrorToString(MFRC522_Error_t error);

bool MFRC522_FormatUid(const MFRC522_Card_t *card,
                       char *buffer,
                       size_t buffer_size);
bool MFRC522_UidEquals(const MFRC522_Card_t *card,
                       const uint8_t *uid,
                       uint8_t uid_size);

#ifdef __cplusplus
}
#endif

#endif /* MFRC522_H */
