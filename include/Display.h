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
        enum Page {
            PAGE_O2,
            PAGE_INFO,
            PAGE_WARNING,
            PAGE_COUNT
        };

        enum InfoPageAction {
            INFO_PAGE_NO_ACTION,
            INFO_PAGE_BRIGHTNESS_SETTINGS_HANDLED,
            INFO_PAGE_RESET_MIN_MAX,
            INFO_PAGE_CALIBRATE
        };

        enum CalibrationConfirmationAction {
            CALIBRATION_CONFIRMATION_NO_ACTION,
            CALIBRATION_CONFIRMATION_CANCEL,
            CALIBRATION_CONFIRMATION_OK
        };

        enum SwipeDirection {
            SWIPE_NONE,
            SWIPE_LEFT,
            SWIPE_RIGHT
        };

        Arduino_DataBus*            _bus;
        Arduino_GFX*                _panel;
        Arduino_GFX*                _gfx;
        Page                        _currentPage;
        bool                        _touchAvailable;
        bool                        _touchPressed;
        bool                        _longPressFired;
        bool                        _tapMoved;
        bool                        _showResetConfirmation;
        bool                        _showBrightnessSettings;
        bool                        _brightnessSliderDragging;
        uint8_t                     _backlightPercent;
        unsigned long               _touchStartedAt;
        unsigned long               _resetConfirmationStartedAt;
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
        void                        drawBrightnessSlider();
        void                        drawBrightnessSettingsPage();
        void                        drawButton(int16_t x, int16_t y,
                                                int16_t width, int16_t height,
                                                const char* label, uint16_t color);
        void                        setBacklightPercent(uint8_t percent);
        void                        drawAirQualityGauge(float o2Value, bool calibrated);
        void                        drawPageIndicators(uint8_t activePage);
        void                        playStartupAnimation();
        void                        drawScaledBootLogo(uint16_t size);
        bool                        readTouchRegister(uint8_t reg, uint8_t& value);
        bool                        readTouchCoordinates(uint16_t& x, uint16_t& y);
        bool                        pollTap(uint16_t& x, uint16_t& y);
        bool                        pollBrightnessSlider();
        InfoPageAction              pollInfoPageAction();
        CalibrationConfirmationAction pollCalibrationConfirmationAction();
        bool                        pollCalibrationCancelButton();
        SwipeDirection              pollSwipe();
        void                        printO2Page(float o2Value, bool calibrated,
                                                 uint8_t batteryPercent,
                                                 bool hasO2Extremes, float minimumO2,
                                                 float maximumO2, bool o2ValueUncertain);
        void                        printInfoPage(float cellVoltage, float o2Value,
                                                  bool calibrated, uint8_t batteryPercent,
                                                  bool cellVoltageInExpectedAirRange);
        void                        printDisclaimerPage(uint8_t batteryPercent);

    public:
        enum TouchContext {
            TOUCH_PAGE_NAVIGATION,
            TOUCH_CALIBRATION_CONFIRMATION,
            TOUCH_CALIBRATION_PROGRESS
        };

        enum TouchAction {
            TOUCH_ACTION_NONE,
            TOUCH_ACTION_RESET_MIN_MAX,
            TOUCH_ACTION_START_CALIBRATION,
            TOUCH_ACTION_CONFIRM_CALIBRATION,
            TOUCH_ACTION_CANCEL_CALIBRATION
        };

                                    Display();
        void                        begin();

    public:
        void                        printCurrentPage(float cellVoltage, float o2Value,
                                                     bool calibrated, uint8_t batteryPercent,
                                                     bool hasO2Extremes, float minimumO2,
                                                     float maximumO2,
                                                     bool cellVoltageInExpectedAirRange);
        TouchAction                 pollTouch(TouchContext context);
        void                        showCalibrationPage(float cellVoltage, const char* status,
                                                         uint8_t stabilityPercent,
                                                         uint8_t batteryPercent,
                                                         bool voltageOutOfRange,
                                                         bool cancellable);
        void                        showCalibrationInstructionsPage(uint8_t batteryPercent);
};