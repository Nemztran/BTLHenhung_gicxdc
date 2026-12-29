#include <gui/graphscreen_screen/GraphScreenView.hpp>
#include <touchgfx/Color.hpp>

GraphScreenView::GraphScreenView()
    : currentMaxY(3000)
{
}

void GraphScreenView::setupScreen()
{
    GraphScreenViewBase::setupScreen();
}

void GraphScreenView::tearDownScreen()
{
    GraphScreenViewBase::tearDownScreen();
}

void GraphScreenView::goToDashboard()
{
    application().gotoDashboardScreenScreenNoTransition();
}

void GraphScreenView::goToSettings()
{
    application().gotoSettingsScreenScreenNoTransition();
}

void GraphScreenView::loadHistory(const uint16_t *history, uint16_t count)
{
    graphPpm.clear();
    for (uint16_t i = 0U; i < count; ++i)
    {
        graphPpm.addDataPoint((int)history[i]);
    }
    graphPpm.invalidate();
}

void GraphScreenView::appendDataPoint(uint16_t ppm)
{
    graphPpm.addDataPoint((int)ppm);
    graphPpm.invalidate();
}

void GraphScreenView::updateSnapshot(const AppSnapshot_t &snapshot)
{
    if (!snapshot.mq6_ok)
    {
        Unicode::snprintf(txtGraphPpmBuffer, TXTGRAPHPPM_SIZE, "ERR");
    }
    else if (snapshot.mq6_over_range)
    {
        Unicode::snprintf(txtGraphPpmBuffer, TXTGRAPHPPM_SIZE, ">9999");
    }
    else
    {
        Unicode::snprintf(txtGraphPpmBuffer, TXTGRAPHPPM_SIZE, "%u", snapshot.ppm);
    }
    txtGraphPpm.invalidate();

    touchgfx::colortype statusColor = touchgfx::Color::getColorFromRGB(34, 197, 94);
    switch (snapshot.gas_level)
    {
    case GAS_LEVEL_SAFE:
        Unicode::snprintf(txtGraphStatusBuffer, TXTGRAPHSTATUS_SIZE, "SAFE");
        statusColor = touchgfx::Color::getColorFromRGB(34, 197, 94);
        break;
    case GAS_LEVEL_WARNING:
        Unicode::snprintf(txtGraphStatusBuffer, TXTGRAPHSTATUS_SIZE, "WARNING");
        statusColor = touchgfx::Color::getColorFromRGB(234, 179, 8);
        break;
    case GAS_LEVEL_DANGER:
        Unicode::snprintf(txtGraphStatusBuffer, TXTGRAPHSTATUS_SIZE, "DANGER");
        statusColor = touchgfx::Color::getColorFromRGB(239, 68, 68);
        break;
    case GAS_LEVEL_SENSOR_ERROR:
    default:
        Unicode::snprintf(txtGraphStatusBuffer, TXTGRAPHSTATUS_SIZE, "SENSOR ERR");
        statusColor = touchgfx::Color::getColorFromRGB(100, 116, 139);
        break;
    }
    boxGraphStatus.setColor(statusColor);
    boxGraphStatus.invalidate();
    txtGraphStatus.invalidate();

    Unicode::snprintf(txtGraphThreshBuffer, TXTGRAPHTHRESH_SIZE,
                      "T1:%u  T2:%u", snapshot.threshold_1, snapshot.threshold_2);
    txtGraphThresh.invalidate();

    int32_t scaleMax = 3000;
    if ((int32_t)snapshot.threshold_2 + 500 > scaleMax)
    {
        scaleMax = (int32_t)snapshot.threshold_2 + 500;
    }
    if (scaleMax != currentMaxY)
    {
        currentMaxY = scaleMax;
        graphPpm.setGraphRangeY(0, currentMaxY);
        graphPpm.invalidate();
    }

    const int16_t graphY = graphPpm.getY();
    const int16_t graphH = graphPpm.getHeight();
    const int16_t lineH = boxT1Line.getHeight();

    int32_t t1Y = graphY + graphH - ((int32_t)snapshot.threshold_1 * graphH) / currentMaxY;
    int32_t t2Y = graphY + graphH - ((int32_t)snapshot.threshold_2 * graphH) / currentMaxY;
    if (t1Y < graphY)
        t1Y = graphY;
    if (t1Y > graphY + graphH - lineH)
        t1Y = graphY + graphH - lineH;
    if (t2Y < graphY)
        t2Y = graphY;
    if (t2Y > graphY + graphH - lineH)
        t2Y = graphY + graphH - lineH;

    boxT1Line.invalidate();
    boxT1Line.setY((int16_t)t1Y);
    boxT1Line.invalidate();

    boxT2Line.invalidate();
    boxT2Line.setY((int16_t)t2Y);
    boxT2Line.invalidate();
}
