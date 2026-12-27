#ifndef MODEL_HPP
#define MODEL_HPP

#include <stdint.h>

class ModelListener;

class Model
{
public:
    Model();

    void bind(ModelListener* listener)
    {
        modelListener = listener;
    }

    void tick();

    bool saveThresholds(uint16_t threshold1, uint16_t threshold2);
    void setSettingsVisible(bool visible);
    uint16_t getGraphHistory(uint16_t* outPpm, uint16_t maxCount) const;

protected:
    ModelListener* modelListener;
};

#endif // MODEL_HPP
