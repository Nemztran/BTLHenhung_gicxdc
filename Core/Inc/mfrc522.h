#ifndef MFRC522_H
#define MFRC522_H

#ifdef __cplusplus
extern "C"
{
#endif

#include "main.h"
#include <stdbool.h>
#include <stdint.h>

#define MFRC522_MAX_UID_SIZE 10U

typedef struct
{
    uint8_t uid[MFRC522_MAX_UID_SIZE];
    uint8_t uid_size;
    bool valid;
} MFRC522_Card_t;

bool MFRC522_Init(void);
bool MFRC522_CheckConnection(void);
bool MFRC522_IsCardPresent(void);
bool MFRC522_ReadCard(MFRC522_Card_t *card);
void MFRC522_Halt(void);

#ifdef __cplusplus
}
#endif

#endif /* MFRC522_H */
