#include <gui/dashboardscreen_screen/DashboardScreenView.hpp>
#include <gui/dashboardscreen_screen/DashboardScreenPresenter.hpp>

DashboardScreenPresenter::DashboardScreenPresenter(DashboardScreenView &v)
    : view(v)
{
}

void DashboardScreenPresenter::activate()
{
}

void DashboardScreenPresenter::deactivate()
{
}

void DashboardScreenPresenter::onAppDataUpdated(const AppSnapshot_t &snapshot)
{
    view.updateSnapshot(snapshot);
}

void DashboardScreenPresenter::onHardwareButton(AppUiEvent_t event)
{
    if (event == APP_UI_EVENT_SHORT_PRESS)
    {
        view.goToGraph();
    }
    else if (event == APP_UI_EVENT_SETTINGS)
    {
        view.goToSettings();
    }
}