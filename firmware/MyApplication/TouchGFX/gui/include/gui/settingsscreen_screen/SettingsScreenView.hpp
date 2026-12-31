#ifndef SETTINGSSCREENVIEW_HPP
#define SETTINGSSCREENVIEW_HPP

#include <gui_generated/settingsscreen_screen/SettingsScreenViewBase.hpp>
#include <gui/settingsscreen_screen/SettingsScreenPresenter.hpp>

class SettingsScreenView : public SettingsScreenViewBase
{
public:
    SettingsScreenView();
    virtual ~SettingsScreenView() {}
    virtual void setupScreen();
    virtual void tearDownScreen();

    void updateSnapshot(const AppSnapshot_t &snapshot);
    void goToDashboard();

    virtual void onSelectT1Clicked();
    virtual void onSelectT2Clicked();
    virtual void onKey0Clicked();
    virtual void onKey1Clicked();
    virtual void onKey2Clicked();
    virtual void onKey3Clicked();
    virtual void onKey4Clicked();
    virtual void onKey5Clicked();
    virtual void onKey6Clicked();
    virtual void onKey7Clicked();
    virtual void onKey8Clicked();
    virtual void onKey9Clicked();
    virtual void onClearClicked();
    virtual void onDelClicked();
    virtual void onSaveClicked();
    virtual void onExitClicked();

protected:
    void appendDigit(uint8_t digit);
    void refreshInputs();
    void setMessage(const char *text, uint8_t r, uint8_t g, uint8_t b);

    uint16_t draftT1;
    uint16_t draftT2;
    uint8_t editingField;
    bool initialized;
    bool rfidAuthorized;
};

#endif // SETTINGSSCREENVIEW_HPP
