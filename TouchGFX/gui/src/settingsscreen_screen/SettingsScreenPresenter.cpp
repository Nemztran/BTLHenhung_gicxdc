#include <gui/settingsscreen_screen/SettingsScreenView.hpp>
#include <gui/settingsscreen_screen/SettingsScreenPresenter.hpp>

SettingsScreenPresenter::SettingsScreenPresenter(SettingsScreenView &v)
    : view(v)
{
}

void SettingsScreenPresenter::activate()
{
    model->setSettingsVisible(true);
}

void SettingsScreenPresenter::deactivate()
{
    model->setSettingsVisible(false);
}

void SettingsScreenPresenter::onAppDataUpdated(const AppSnapshot_t &snapshot)
{
    view.updateSnapshot(snapshot);
}

void SettingsScreenPresenter::onHardwareButton(AppUiEvent_t event)
{
    if (event == APP_UI_EVENT_SETTINGS)
    {
        view.goToDashboard();
    }
}

bool SettingsScreenPresenter::saveThresholds(uint16_t t1, uint16_t t2)
{
    return model->saveThresholds(t1, t2);
}