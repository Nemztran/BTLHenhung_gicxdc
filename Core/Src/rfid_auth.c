#include "rfid_auth.h"

#include <stddef.h>
#include <string.h>

/*
 * =====================================================================
 * DANH SACH THE DUOC PHEP (CHI PHUC VU DEMO)
 * =====================================================================
 * Cach lay UID that:
 * 1. Nap che do bring-up (PeripheralTest_RunRfidOnce) hoac doc log UART.
 * 2. Quet the trang / keyfob can cap quyen truoc RC522.
 * 3. Chep chuoi byte UID (vd: A1:B2:C3:D4) vao mang ben duoi.
 *
 * Mac dinh de trong (fail-closed): khong co the nao duoc phep cho den
 * khi nhom khai bao UID that cua minh.
 */
static const RfidAuth_Entry_t rfid_default_cards[] = {
    /*
     * Vi du (xoa #if 0 sau khi thay bang UID that cua nhom):
     * { .uid = {0xA1U, 0xB2U, 0xC3U, 0xD4U}, .uid_size = 4U, .label = "ADMIN_CARD_1" },
     * { .uid = {0x11U, 0x22U, 0x33U, 0x44U}, .uid_size = 4U, .label = "KEYFOB_DEMO"  },
     */
    { .uid = {0U}, .uid_size = 0U, .label = NULL }
};

static RfidAuth_Entry_t rfid_whitelist[RFID_AUTH_MAX_CARDS];
static uint8_t rfid_whitelist_count = 0U;

static bool RfidAuth_IsValidUid(const uint8_t *uid, uint8_t uid_size)
{
    if ((uid == NULL) || (uid_size == 0U) || (uid_size > MFRC522_MAX_UID_SIZE))
    {
        return false;
    }

    uint8_t or_all = 0U;
    for (uint8_t i = 0U; i < uid_size; i++)
    {
        or_all |= uid[i];
    }

    return or_all != 0U;
}

static const RfidAuth_Entry_t *RfidAuth_FindEntry(const MFRC522_Card_t *card)
{
    if ((card == NULL) || (!card->valid) ||
        !RfidAuth_IsValidUid(card->uid, card->uid_size))
    {
        return NULL;
    }

    for (uint8_t i = 0U; i < rfid_whitelist_count; i++)
    {
        if (MFRC522_UidEquals(card,
                              rfid_whitelist[i].uid,
                              rfid_whitelist[i].uid_size))
        {
            return &rfid_whitelist[i];
        }
    }

    return NULL;
}

void RfidAuth_Clear(void)
{
    memset(rfid_whitelist, 0, sizeof(rfid_whitelist));
    rfid_whitelist_count = 0U;
}

void RfidAuth_Init(void)
{
    RfidAuth_Clear();

    const size_t total = sizeof(rfid_default_cards) / sizeof(rfid_default_cards[0]);
    for (size_t i = 0U; i < total; i++)
    {
        if (rfid_default_cards[i].uid_size != 0U)
        {
            (void)RfidAuth_AddCard(rfid_default_cards[i].uid,
                                   rfid_default_cards[i].uid_size,
                                   rfid_default_cards[i].label);
        }
    }
}

bool RfidAuth_AddCard(const uint8_t *uid, uint8_t uid_size, const char *label)
{
    if (!RfidAuth_IsValidUid(uid, uid_size))
    {
        return false;
    }

    /* Tranh luu trung lap UID. */
    for (uint8_t i = 0U; i < rfid_whitelist_count; i++)
    {
        if ((rfid_whitelist[i].uid_size == uid_size) &&
            (memcmp(rfid_whitelist[i].uid, uid, uid_size) == 0))
        {
            rfid_whitelist[i].label = label;
            return true;
        }
    }

    if (rfid_whitelist_count >= RFID_AUTH_MAX_CARDS)
    {
        return false;
    }

    RfidAuth_Entry_t *slot = &rfid_whitelist[rfid_whitelist_count];
    memset(slot, 0, sizeof(*slot));
    memcpy(slot->uid, uid, uid_size);
    slot->uid_size = uid_size;
    slot->label = label;
    rfid_whitelist_count++;

    return true;
}

bool RfidAuth_IsAuthorized(const MFRC522_Card_t *card)
{
    return RfidAuth_FindEntry(card) != NULL;
}

const char *RfidAuth_GetCardLabel(const MFRC522_Card_t *card)
{
    const RfidAuth_Entry_t *entry = RfidAuth_FindEntry(card);
    return (entry != NULL) ? entry->label : NULL;
}

uint8_t RfidAuth_GetCount(void)
{
    return rfid_whitelist_count;
}

bool RfidAuth_IsConfigured(void)
{
    return rfid_whitelist_count > 0U;
}
