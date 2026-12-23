#pragma once

#include <Arduino_GFX_Library.h>
#include <bootLogo.h>

#define TFT_SCK  6
#define TFT_MOSI 7
#define TFT_MISO GFX_NOT_DEFINED
#define TFT_CS   10
#define TFT_DC   2
#define TFT_RST  GFX_NOT_DEFINED // Le reset est géré matériellement sur cette carte
#define TFT_BL   3               // Rétroéclairage

#define PIN_TP_SDA    4     // CST816 touch (bit-banged, C3 has one I2C unit)
#define PIN_TP_SCL    5
#define PIN_TP_INT    0
#define PIN_TP_RST    1

#define BACKGROUND  0x000

class Display {
    private:
        Arduino_DataBus*            _bus;
        Arduino_GFX*                _panel;
        Arduino_GFX*                _gfx;
        bool                        _touchAvailable;
        bool                        _touchPressed;
        bool                        _longPressFired;
        unsigned long               _touchStartedAt;
        uint16_t                    _touchStartX;
        uint16_t                    _touchStartY;

        void                        drawSevenSegmentDigit(char digit, int16_t x, int16_t y,
                                                           int16_t width, int16_t height,
                                                           uint16_t color);
        void                        drawSevenSegment(char digit, int16_t x, int16_t y,
                                                       int16_t width, int16_t height,
                                                       uint16_t color);
        void                        drawSevenSegmentDecimal(int16_t x, int16_t y,
                                                             int16_t height,
                                                             uint16_t color);
        void                        drawBatteryIcon(uint8_t batteryPercent);
        void                        drawAirQualityGauge(float o2Value, bool calibrated);
        void                        drawPageIndicators(bool infoPageActive);
        void                        playStartupAnimation();
        void                        drawScaledBootLogo(uint16_t size);
        bool                        readTouchRegister(uint8_t reg, uint8_t& value);
        bool                        readTouchCoordinates(uint16_t& x, uint16_t& y);

    public:
                                    Display();
        void                        begin();

    public:
        void                        printO2Page(float o2Value, bool calibrated,
                                                 uint8_t batteryPercent,
                                                 bool hasO2Extremes, float minimumO2,
                                                 float maximumO2, bool o2ValueUncertain);
        void                        printInfoPage(float cellVoltage, float o2Value,
                                                  bool calibrated, uint8_t batteryPercent,
                                                  bool cellVoltageInExpectedAirRange);
        void                        showCalibrationPage(float cellVoltage, const char* status,
                                                         uint8_t stabilityPercent,
                                                         uint8_t batteryPercent,
                                                         bool voltageOutOfRange);
        bool                        pollSwipe();
        bool                        pollLongPress();
        bool                        pollShortPress();
};