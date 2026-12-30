#include <gui/model/Model.hpp>
#include <gui/model/ModelListener.hpp>

#include "mock_peripherals.h"

#include <assert.h>
#include <stdio.h>

class SpyListener : public ModelListener
{
public:
    SpyListener() : dataCount(0), buttonCount(0), lastEvent(APP_UI_EVENT_NONE) {}

    void onAppDataUpdated(const AppSnapshot_t& snapshot) override
    {
        lastSnapshot = snapshot;
        dataCount++;
    }

    void onHardwareButton(AppUiEvent_t event) override
    {
        lastEvent = event;
        buttonCount++;
    }

    AppSnapshot_t lastSnapshot;
    int dataCount;
    int buttonCount;
    AppUiEvent_t lastEvent;
};

int main()
{
    MockPeripherals_Reset();
    AppBackend_Init();

    Model model;
    SpyListener listener;
    model.bind(&listener);
    listener.bind(&model);

    uint32_t now = 0U;
    AppBackend_Tick(now);

    /* Nạp mẫu ADC SAFE (~53 ppm với MQ6_R0=3665, T1=100) và giả lập nhấn ngắn B1 */
    mock_hw.button_pressed = true;
    for (int i = 0; i < 15; i++) {
        MockPeripherals_FeedAdc(1620U);
        now += 10U;
        AppBackend_Tick(now);
    }
    mock_hw.button_pressed = false;
    for (int i = 0; i < 4; i++) {
        MockPeripherals_FeedAdc(1620U);
        now += 10U;
        AppBackend_Tick(now);
    }

    model.tick();

    assert(listener.dataCount == 1);
    assert(listener.buttonCount == 1);
    assert(listener.lastEvent == APP_UI_EVENT_SHORT_PRESS);
    assert(listener.lastSnapshot.mq6_ok == true);
    assert(listener.lastSnapshot.gas_level == GAS_LEVEL_SAFE);
    assert(listener.lastSnapshot.ppm >= 40U && listener.lastSnapshot.ppm <= 70U);

    uint16_t hist[10];
    assert(model.getGraphHistory(hist, 10U) <= 10U);

    printf("ALL TOUCHGFX MODEL C++ TESTS PASSED!\n");
    return 0;
}
