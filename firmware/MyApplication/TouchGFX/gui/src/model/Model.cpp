#include <gui/model/Model.hpp>
#include <gui/model/ModelListener.hpp>

#include "app_backend.h"
#ifndef SIMULATOR
#include "stm32f4xx_hal.h"
#endif

#ifdef SIMULATOR
#include <string.h>

namespace
{
AppSnapshot_t simSnapshot = {
    1200U, 967U, 1934U, 650U,
    APP_DEFAULT_THRESHOLD_1, APP_DEFAULT_THRESHOLD_2,
    GAS_LEVEL_SAFE,
    9U, 30U, 0U,
    1U, 1U, 26U,
    true, true, false, true, false, RFID_STATUS_IDLE,
    0U
};
uint32_t simTickCounter = 0U;
uint16_t simHistory[APP_GRAPH_HISTORY_CAPACITY] = { 650U };
uint16_t simHistoryHead = 1U;
uint16_t simHistoryCount = 1U;
}
#endif

Model::Model() :
    modelListener(0)
{
}

void Model::tick()
{
    if (modelListener == 0)
    {
        return;
    }

#ifndef SIMULATOR
    AppBackend_Tick(HAL_GetTick());

    AppSnapshot_t snapshot;
    AppBackend_GetSnapshot(&snapshot);
    modelListener->onAppDataUpdated(snapshot);

    AppUiEvent_t event = AppBackend_GetAndClearUiEvent();
    while (event != APP_UI_EVENT_NONE)
    {
        modelListener->onHardwareButton(event);
        event = AppBackend_GetAndClearUiEvent();
    }
#else
    simTickCounter++;
    if ((simTickCounter % 60U) == 0U)
    {
        simSnapshot.second = (uint8_t)((simSnapshot.second + 1U) % 60U);
        simSnapshot.ppm = (uint16_t)(500U + ((simTickCounter * 17U) % 2000U));
        if (!simSnapshot.mq6_ok)
        {
            simSnapshot.gas_level = GAS_LEVEL_SENSOR_ERROR;
        }
        else if (simSnapshot.ppm < simSnapshot.threshold_1)
        {
            simSnapshot.gas_level = GAS_LEVEL_SAFE;
        }
        else if (simSnapshot.ppm <= simSnapshot.threshold_2)
        {
            simSnapshot.gas_level = GAS_LEVEL_WARNING;
        }
        else
        {
            simSnapshot.gas_level = GAS_LEVEL_DANGER;
        }
        simSnapshot.graph_seq++;
        simHistory[simHistoryHead] = simSnapshot.ppm;
        simHistoryHead = (uint16_t)((simHistoryHead + 1U) % APP_GRAPH_HISTORY_CAPACITY);
        if (simHistoryCount < APP_GRAPH_HISTORY_CAPACITY)
        {
            simHistoryCount++;
        }
    }
    modelListener->onAppDataUpdated(simSnapshot);
#endif
}

bool Model::saveThresholds(uint16_t threshold1, uint16_t threshold2)
{
#ifndef SIMULATOR
    return AppBackend_SetThresholds(threshold1, threshold2);
#else
    if (!simSnapshot.rfid_authorized ||
        threshold1 >= threshold2 ||
        threshold2 > APP_THRESHOLD_MAX)
    {
        return false;
    }
    simSnapshot.threshold_1 = threshold1;
    simSnapshot.threshold_2 = threshold2;
    if (!simSnapshot.mq6_ok)
    {
        simSnapshot.gas_level = GAS_LEVEL_SENSOR_ERROR;
    }
    else if (simSnapshot.ppm < threshold1)
    {
        simSnapshot.gas_level = GAS_LEVEL_SAFE;
    }
    else if (simSnapshot.ppm <= threshold2)
    {
        simSnapshot.gas_level = GAS_LEVEL_WARNING;
    }
    else
    {
        simSnapshot.gas_level = GAS_LEVEL_DANGER;
    }
    return true;
#endif
}

void Model::setSettingsVisible(bool visible)
{
#ifndef SIMULATOR
    AppBackend_SetSettingsVisible(visible);
#else
    simSnapshot.rfid_authorized = visible;
    simSnapshot.rfid_status = visible ? RFID_STATUS_AUTHORIZED : RFID_STATUS_IDLE;
#endif
}

uint16_t Model::getGraphHistory(uint16_t* outPpm, uint16_t maxCount) const
{
#ifndef SIMULATOR
    return AppBackend_GetGraphHistory(outPpm, maxCount);
#else
    if (outPpm == 0 || maxCount == 0U)
    {
        return 0U;
    }
    uint16_t copyCount = simHistoryCount;
    if (copyCount > maxCount)
    {
        copyCount = maxCount;
    }
    uint16_t startIdx = (uint16_t)((simHistoryHead + APP_GRAPH_HISTORY_CAPACITY - copyCount) % APP_GRAPH_HISTORY_CAPACITY);
    for (uint16_t i = 0U; i < copyCount; ++i)
    {
        outPpm[i] = simHistory[(startIdx + i) % APP_GRAPH_HISTORY_CAPACITY];
    }
    return copyCount;
#endif
}
