#ifndef GRAPHSCREENVIEW_HPP
#define GRAPHSCREENVIEW_HPP

#include <gui_generated/graphscreen_screen/GraphScreenViewBase.hpp>
#include <gui/graphscreen_screen/GraphScreenPresenter.hpp>

class GraphScreenView : public GraphScreenViewBase
{
public:
    GraphScreenView();
    virtual ~GraphScreenView() {}
    virtual void setupScreen();
    virtual void tearDownScreen();

    void loadHistory(const uint16_t *history, uint16_t count);
    void appendDataPoint(uint16_t ppm);
    void updateSnapshot(const AppSnapshot_t &snapshot);
    void goToDashboard();
    void goToSettings();

protected:
    int32_t currentMaxY;
};

#endif // GRAPHSCREENVIEW_HPP
