#include <gui/graphscreen_screen/GraphScreenView.hpp>
#include <gui/graphscreen_screen/GraphScreenPresenter.hpp>

GraphScreenPresenter::GraphScreenPresenter(GraphScreenView &v)
    : view(v), hasGraphSeq(false), lastGraphSeq(0U)
{
}

void GraphScreenPresenter::activate()
{
    hasGraphSeq = false;
    lastGraphSeq = 0U;

    uint16_t history[APP_GRAPH_HISTORY_CAPACITY];
    uint16_t count = model->getGraphHistory(history, APP_GRAPH_HISTORY_CAPACITY);
    view.loadHistory(history, count);
}

void GraphScreenPresenter::deactivate()
{
}

void GraphScreenPresenter::onAppDataUpdated(const AppSnapshot_t &snapshot)
{
    view.updateSnapshot(snapshot);

    if (!hasGraphSeq)
    {
        lastGraphSeq = snapshot.graph_seq;
        hasGraphSeq = true;
    }
    else if (snapshot.graph_seq != lastGraphSeq)
    {
        lastGraphSeq = snapshot.graph_seq;
        if (snapshot.mq6_ok)
        {
            view.appendDataPoint(snapshot.ppm);
        }
    }
}

void GraphScreenPresenter::onHardwareButton(AppUiEvent_t event)
{
    if (event == APP_UI_EVENT_SHORT_PRESS)
    {
        view.goToDashboard();
    }
    else if (event == APP_UI_EVENT_SETTINGS)
    {
        view.goToSettings();
    }
}