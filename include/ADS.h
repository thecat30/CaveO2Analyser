#pragma once
#include <Adafruit_ADS1X15.h>
#include <Preferences.h>

#define PIN_ADS_SDA   20
#define PIN_ADS_SCL   21

#define SINGLE        1

class ADS {
    private:
        Adafruit_ADS1115    _ads;
        bool                _calibrated;
        float               _cellCoefficient;
        Preferences         _preferences;

    public:
                            ADS();
        void                begin();

    public:
        float               getCellVoltage();
        uint8_t             getBatteryPercent();

    public:
        bool                calibrateCell();
        float               getO2Value();
        bool                isCellCalibrated();

};