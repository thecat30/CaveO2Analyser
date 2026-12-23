#pragma once
#include <Adafruit_ADS1X15.h>
#include <Preferences.h>

#define PIN_ADS_SDA   20
#define PIN_ADS_SCL   21

#define SINGLE        1

class ADS {
    private:
        static const uint8_t CALIBRATION_WINDOW_SIZE = 10;

        Adafruit_ADS1115    _ads;
        bool                _calibrated;
        float               _cellCoefficient;
        Preferences         _preferences;
        float               _calibrationSamples[CALIBRATION_WINDOW_SIZE];
        uint8_t             _calibrationSampleCount;
        uint8_t             _calibrationSampleIndex;
        unsigned long       _calibrationStartedAt;
        unsigned long       _calibrationStableSince;
        float               _calibrationCellVoltage;
        uint8_t             _calibrationProgress;
        float               _cellVoltageSamples[CALIBRATION_WINDOW_SIZE];
        uint8_t             _cellVoltageSampleCount;
        uint8_t             _cellVoltageSampleIndex;
        float               _averageCellVoltage;
        bool                _hasO2Extremes;
        float               _minimumO2;
        float               _maximumO2;

    public:
        enum CalibrationStatus {
            CALIBRATION_IDLE,
            CALIBRATION_WAITING,
            CALIBRATION_STABLE,
            CALIBRATION_UNSTABLE,
            CALIBRATION_SUCCEEDED,
            CALIBRATION_FAILED,
            CALIBRATION_CANCELLED,
            CALIBRATION_TIMED_OUT
        };

    private:
        CalibrationStatus   _calibrationStatus;

    public:
                            ADS();
        void                begin();

    public:
        float               getCellVoltage();
        float               getAverageCellVoltage() const;
        uint8_t             getBatteryPercent();

    public:
        void                startCalibration();
        CalibrationStatus   updateCalibration();
        void                cancelCalibration();
        float               getCalibrationCellVoltage() const;
        uint8_t             getCalibrationProgress() const;
        float               getO2Value();
        bool                hasO2Extremes() const;
        float               getMinimumO2Value() const;
        float               getMaximumO2Value() const;
        void                resetO2Extremes();
        bool                isCellCalibrated();
        bool                isCellVoltageInExpectedAirRange() const;
        bool                isCalibrationVoltageOutOfExpectedAirRange() const;

};