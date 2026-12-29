#ifndef RFID_AUTH_H
#define RFID_AUTH_H

#ifdef __cplusplus
extern "C" {
#endif

#include "mfrc522.h"
#include <stdbool.h>
#include <stdint.h>

/*
 * So luong the RFID toi da co the luu trong danh sach duoc phep (demo).
 */
#ifndef RFID_AUTH_MAX_CARDS
#define RFID_AUTH_MAX_CARDS 8U
#endif

typedef struct
{
    uint8_t uid[MFRC522_MAX_UID_SIZE];
    uint8_t uid_size;
    const char *label;
} RfidAuth_Entry_t;

/*
 * Nap danh sach the duoc phep mac dinh (cau hinh trong rfid_auth.c).
 * Goi mot lan trong AppBackend_Init().
 */
void RfidAuth_Init(void);

/*
 * Xoa toan bo danh sach the dang luu trong RAM.
 */
void RfidAuth_Clear(void);

/*
 * Them mot the vao danh sach duoc phep trong RAM (khong trung lap).
 */
bool RfidAuth_AddCard(const uint8_t *uid, uint8_t uid_size, const char *label);

/*
 * Kiem tra the co nam trong danh sach duoc phep hay khong.
 * Neu danh sach rong, ham tra ve false (fail-closed) de tranh chap nhan moi the.
 *
 * Luu y bao mat: xac thuc theo UID chi phuc vu demo/hoc tap,
 * khong thay the co che mat ma thuc te vi UID co the bi sao chep.
 */
bool RfidAuth_IsAuthorized(const MFRC522_Card_t *card);

/*
 * Tra ve nhan (label) cua the neu duoc phep, nguoc lai tra ve NULL.
 */
const char *RfidAuth_GetCardLabel(const MFRC522_Card_t *card);

/*
 * So luong the hien co trong danh sach duoc phep.
 */
uint8_t RfidAuth_GetCount(void);

/*
 * Tra ve true neu da cau hinh it nhat 1 the hop le trong danh sach.
 */
bool RfidAuth_IsConfigured(void);

#ifdef __cplusplus
}
#endif

#endif /* RFID_AUTH_H */
