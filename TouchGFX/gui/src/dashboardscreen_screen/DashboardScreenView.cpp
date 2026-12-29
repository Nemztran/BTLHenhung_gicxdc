#include <gui/dashboardscreen_screen/DashboardScreenView.hpp>
#include <touchgfx/Color.hpp>

DashboardScreenView::DashboardScreenView()
{
}

void DashboardScreenView::setupScreen()
{
    DashboardScreenViewBase::setupScreen();
}

void DashboardScreenView::tearDownScreen()
{
    DashboardScreenViewBase::tearDownScreen();
}

void DashboardScreenView::goToGraph()
{
    application().gotoGraphScreenScreenNoTransition();
}

void DashboardScreenView::goToSettings()
{
    application().gotoSettingsScreenScreenNoTransition();
}

void DashboardScreenView::updateSnapshot(const AppSnapshot_t &snapshot)
{
    if (!snapshot.mq6_ok)
    {
        Unicode::snprintf(txtPpmBuffer, TXTPPM_SIZE, "ERR");
    }
    else if (snapshot.mq6_over_range)
    {
        Unicode::snprintf(txtPpmBuffer, TXTPPM_SIZE, ">9999");
    }
    else
    {
        Unicode::snprintf(txtPpmBuffer, TXTPPM_SIZE, "%u", snapshot.ppm);
    }
    txtPpm.invalidate();

    if (!snapshot.rtc_ok)
    {
        Unicode::snprintf(txtDateTimeBuffer, TXTDATETIME_SIZE, "RTC ERR");
    }
    else
    {
        Unicode::snprintf(txtDateTimeBuffer, TXTDATETIME_SIZE,
                          "%02u/%02u/20%02u %02u:%02u:%02u",
                          snapshot.date, snapshot.month, snapshot.year,
                          snapshot.hour, snapshot.minute, snapshot.second);
    }
    txtDateTime.invalidate();

    if (!snapshot.mq6_ok)
    {
        Unicode::snprintf(txtVoltageBuffer, TXTVOLTAGE_SIZE, "--.--");
    }
    else
    {
        uint16_t vInt = snapshot.mq6_voltage_mv / 1000U;
        uint16_t vDec = (snapshot.mq6_voltage_mv % 1000U) / 10U;
        Unicode::snprintf(txtVoltageBuffer, TXTVOLTAGE_SIZE, "%u.%02u", vInt, vDec);
    }
    txtVoltage.invalidate();

    touchgfx::colortype statusColor = touchgfx::Color::getColorFromRGB(34, 197, 94);
    switch (snapshot.gas_level)
    {
    case GAS_LEVEL_SAFE:
        Unicode::snprintf(txtStatusBuffer, TXTSTATUS_SIZE, "SAFE");
        statusColor = touchgfx::Color::getColorFromRGB(34, 197, 94);
        break;
    case GAS_LEVEL_WARNING:
        Unicode::snprintf(txtStatusBuffer, TXTSTATUS_SIZE, "WARNING");
        statusColor = touchgfx::Color::getColorFromRGB(234, 179, 8);
        break;
    case GAS_LEVEL_DANGER:
        Unicode::snprintf(txtStatusBuffer, TXTSTATUS_SIZE, "DANGER");
        statusColor = touchgfx::Color::getColorFromRGB(239, 68, 68);
        break;
    case GAS_LEVEL_SENSOR_ERROR:
    default:
        Unicode::snprintf(txtStatusBuffer, TXTSTATUS_SIZE, "SENSOR ERR");
        statusColor = touchgfx::Color::getColorFromRGB(100, 116, 139);
        break;
    }
    boxStatus.setColor(statusColor);
    boxStatus.invalidate();
    txtStatus.invalidate();

    Unicode::snprintf(txtThresholdsBuffer, TXTTHRESHOLDS_SIZE,
                      "T1:%u  T2:%u", snapshot.threshold_1, snapshot.threshold_2);
    txtThresholds.invalidate();

    const int16_t barX = boxBarBg.getX();
    const int16_t barW = boxBarBg.getWidth();
    uint32_t scaleMax = 3000U;
    if ((uint32_t)snapshot.threshold_2 + 500U > scaleMax)
    {
        scaleMax = (uint32_t)snapshot.threshold_2 + 500U;
    }

    int16_t fillW = 0;
    if (!snapshot.mq6_ok)
    {
        fillW = 0;
    }
    else if (snapshot.mq6_over_range || (uint32_t)snapshot.ppm >= scaleMax)
    {
        fillW = barW;
    }
    else
    {
        fillW = (int16_t)(((uint32_t)snapshot.ppm * (uint32_t)barW) / scaleMax);
    }

    boxBarFill.invalidate();
    boxBarFill.setWidth(fillW);
    boxBarFill.setColor(statusColor);
    boxBarFill.invalidate();

    int16_t t1Offset = (int16_t)(((uint32_t)snapshot.threshold_1 * (uint32_t)barW) / scaleMax);
    int16_t t2Offset = (int16_t)(((uint32_t)snapshot.threshold_2 * (uint32_t)barW) / scaleMax);
    if (t1Offset > barW - boxT1Mark.getWidth())
    {
        t1Offset = barW - boxT1Mark.getWidth();
    }
    if (t2Offset > barW - boxT2Mark.getWidth())
    {
        t2Offset = barW - boxT2Mark.getWidth();
    }

    boxT1Mark.invalidate();
    boxT1Mark.setX(barX + t1Offset);
    boxT1Mark.invalidate();

    boxT2Mark.invalidate();
    boxT2Mark.setX(barX + t2Offset);
    boxT2Mark.invalidate();
}