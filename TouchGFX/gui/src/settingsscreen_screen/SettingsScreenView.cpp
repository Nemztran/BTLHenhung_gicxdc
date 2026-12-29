#include <gui/settingsscreen_screen/SettingsScreenView.hpp>
#include <touchgfx/Color.hpp>

SettingsScreenView::SettingsScreenView()
    : draftT1(APP_DEFAULT_THRESHOLD_1),
      draftT2(APP_DEFAULT_THRESHOLD_2),
      editingField(0U),
      initialized(false),
      rfidAuthorized(false)
{
}

void SettingsScreenView::setupScreen()
{
    SettingsScreenViewBase::setupScreen();
}

void SettingsScreenView::tearDownScreen()
{
    SettingsScreenViewBase::tearDownScreen();
}

void SettingsScreenView::goToDashboard()
{
    application().gotoDashboardScreenScreenNoTransition();
}

void SettingsScreenView::setMessage(const char *text, uint8_t r, uint8_t g, uint8_t b)
{
    Unicode::strncpy(txtSetMsgBuffer, text, TXTSETMSG_SIZE - 1);
    txtSetMsgBuffer[TXTSETMSG_SIZE - 1] = 0;
    txtSetMsg.setColor(touchgfx::Color::getColorFromRGB(r, g, b));
    txtSetMsg.invalidate();
}

void SettingsScreenView::refreshInputs()
{
    Unicode::snprintf(txtSetT1Buffer, TXTSETT1_SIZE, "%04u", draftT1);
    txtSetT1.invalidate();

    Unicode::snprintf(txtSetT2Buffer, TXTSETT2_SIZE, "%04u", draftT2);
    txtSetT2.invalidate();

    const touchgfx::colortype activeColor = touchgfx::Color::getColorFromRGB(37, 99, 235);
    const touchgfx::colortype idleColor = touchgfx::Color::getColorFromRGB(51, 65, 85);

    boxT1Bg.setColor((editingField == 0U) ? activeColor : idleColor);
    boxT1Bg.invalidate();

    boxT2Bg.setColor((editingField == 1U) ? activeColor : idleColor);
    boxT2Bg.invalidate();
}

void SettingsScreenView::appendDigit(uint8_t digit)
{
    uint16_t &target = (editingField == 0U) ? draftT1 : draftT2;
    if (target < 1000U)
    {
        target = (uint16_t)(target * 10U + digit);
        refreshInputs();
        setMessage("", 250, 204, 21);
    }
    else
    {
        setMessage("Max 4 digits (DEL/CLR)", 250, 204, 21);
    }
}

void SettingsScreenView::updateSnapshot(const AppSnapshot_t &snapshot)
{
    if (!initialized)
    {
        draftT1 = snapshot.threshold_1;
        draftT2 = snapshot.threshold_2;
        initialized = true;
        refreshInputs();
        setMessage("", 250, 204, 21);
    }

    rfidAuthorized = snapshot.rfid_authorized;

    touchgfx::colortype rfidColor = touchgfx::Color::getColorFromRGB(217, 119, 6);
    switch (snapshot.rfid_status)
    {
    case RFID_STATUS_AUTHORIZED:
        Unicode::snprintf(txtRfidStatusBuffer, TXTRFIDSTATUS_SIZE, "RFID: AUTHORIZED");
        rfidColor = touchgfx::Color::getColorFromRGB(22, 163, 74);
        break;
    case RFID_STATUS_DENIED:
        Unicode::snprintf(txtRfidStatusBuffer, TXTRFIDSTATUS_SIZE, "RFID: DENIED");
        rfidColor = touchgfx::Color::getColorFromRGB(220, 38, 38);
        break;
    case RFID_STATUS_ERROR:
        Unicode::snprintf(txtRfidStatusBuffer, TXTRFIDSTATUS_SIZE, "RFID: ERROR");
        rfidColor = touchgfx::Color::getColorFromRGB(100, 116, 139);
        break;
    case RFID_STATUS_WAITING:
    case RFID_STATUS_IDLE:
    default:
        Unicode::snprintf(txtRfidStatusBuffer, TXTRFIDSTATUS_SIZE, "RFID: SCAN CARD");
        rfidColor = touchgfx::Color::getColorFromRGB(217, 119, 6);
        break;
    }
    boxRfidBg.setColor(rfidColor);
    boxRfidBg.invalidate();
    txtRfidStatus.invalidate();
}

void SettingsScreenView::onSelectT1Clicked()
{
    editingField = 0U;
    refreshInputs();
}

void SettingsScreenView::onSelectT2Clicked()
{
    editingField = 1U;
    refreshInputs();
}

void SettingsScreenView::onKey0Clicked() { appendDigit(0U); }
void SettingsScreenView::onKey1Clicked() { appendDigit(1U); }
void SettingsScreenView::onKey2Clicked() { appendDigit(2U); }
void SettingsScreenView::onKey3Clicked() { appendDigit(3U); }
void SettingsScreenView::onKey4Clicked() { appendDigit(4U); }
void SettingsScreenView::onKey5Clicked() { appendDigit(5U); }
void SettingsScreenView::onKey6Clicked() { appendDigit(6U); }
void SettingsScreenView::onKey7Clicked() { appendDigit(7U); }
void SettingsScreenView::onKey8Clicked() { appendDigit(8U); }
void SettingsScreenView::onKey9Clicked() { appendDigit(9U); }

void SettingsScreenView::onClearClicked()
{
    if (editingField == 0U)
    {
        draftT1 = 0U;
    }
    else
    {
        draftT2 = 0U;
    }
    refreshInputs();
    setMessage("", 250, 204, 21);
}

void SettingsScreenView::onDelClicked()
{
    if (editingField == 0U)
    {
        draftT1 = (uint16_t)(draftT1 / 10U);
    }
    else
    {
        draftT2 = (uint16_t)(draftT2 / 10U);
    }
    refreshInputs();
    setMessage("", 250, 204, 21);
}

void SettingsScreenView::onSaveClicked()
{
    if (!rfidAuthorized)
    {
        setMessage("Scan valid RFID card!", 239, 68, 68);
        return;
    }
    if (draftT1 >= draftT2 || draftT2 > APP_THRESHOLD_MAX)
    {
        setMessage("Need 0 <= T1 < T2 <= 9999", 239, 68, 68);
        return;
    }
    if (presenter->saveThresholds(draftT1, draftT2))
    {
        setMessage("Saved!", 74, 222, 128);
    }
    else
    {
        setMessage("Save rejected!", 239, 68, 68);
    }
}

void SettingsScreenView::onExitClicked()
{
    goToDashboard();
}