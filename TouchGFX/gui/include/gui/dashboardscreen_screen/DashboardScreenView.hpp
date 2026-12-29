#ifndef DASHBOARDSCREENVIEW_HPP
#define DASHBOARDSCREENVIEW_HPP

#include <gui_generated/dashboardscreen_screen/DashboardScreenViewBase.hpp>
#include <gui/dashboardscreen_screen/DashboardScreenPresenter.hpp>

class DashboardScreenView : public DashboardScreenViewBase
{
public:
    DashboardScreenView();
    virtual ~DashboardScreenView() {}
    virtual void setupScreen();
    virtual void tearDownScreen();

    void updateSnapshot(const AppSnapshot_t &snapshot);
    void goToGraph();
    void goToSettings();

protected:
};

#endif // DASHBOARDSCREENVIEW_HPP
