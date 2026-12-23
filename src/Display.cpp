#include <Display.h>
#include <Preferences.h>

namespace {

const uint8_t TOUCH_I2C_ADDRESS = 0x15;
const uint8_t TOUCH_FINGER_COUNT_REGISTER = 0x02;
const uint8_t TOUCH_X_HIGH_REGISTER = 0x03;
const uint8_t TOUCH_X_LOW_REGISTER = 0x04;
const uint8_t TOUCH_Y_HIGH_REGISTER = 0x05;
const uint8_t TOUCH_Y_LOW_REGISTER = 0x06;
const unsigned long LONG_PRESS_DURATION_MS = 1200;
const uint16_t SWIPE_DISTANCE = 40;
const uint32_t BACKLIGHT_PWM_FREQUENCY = 5000;
const uint8_t BACKLIGHT_PWM_RESOLUTION = 8;
const uint8_t MIN_BACKLIGHT_PERCENT = 40;
const uint8_t MAX_BACKLIGHT_PERCENT = 100;
const uint8_t BACKLIGHT_STEP_PERCENT = 10;
const uint8_t BACKLIGHT_STEP_COUNT
    = (MAX_BACKLIGHT_PERCENT - MIN_BACKLIGHT_PERCENT) / BACKLIGHT_STEP_PERCENT;
const int16_t BACKLIGHT_TRACK_X = 50;
const int16_t BACKLIGHT_TRACK_Y = 128;
const int16_t BACKLIGHT_TRACK_WIDTH = 140;
const int16_t BACKLIGHT_TRACK_HEIGHT = 6;
const int16_t INFO_BUTTON_Y = 166;
const int16_t INFO_BUTTON_WIDTH = 88;
const int16_t INFO_BUTTON_HEIGHT = 34;
const int16_t RESET_BUTTON_X = 26;
const int16_t CALIBRATE_BUTTON_X = 126;
const int16_t BRIGHTNESS_BUTTON_X = 76;
const int16_t BRIGHTNESS_BUTTON_Y = 132;
const int16_t BRIGHTNESS_BUTTON_WIDTH = 88;
const int16_t BRIGHTNESS_BUTTON_HEIGHT = 28;
const int16_t BRIGHTNESS_BACK_BUTTON_X = 76;
const int16_t BRIGHTNESS_BACK_BUTTON_Y = 166;
const int16_t CALIBRATION_CANCEL_BUTTON_X = 76;
const int16_t CALIBRATION_CANCEL_BUTTON_Y = 186;
const int16_t CALIBRATION_CANCEL_BUTTON_WIDTH = 88;
const int16_t CALIBRATION_CANCEL_BUTTON_HEIGHT = 30;

void touchDriveLow(uint8_t pin)
{
    digitalWrite(pin, LOW);
    pinMode(pin, OUTPUT);
}

void touchRelease(uint8_t pin)
{
    pinMode(pin, INPUT_PULLUP);
}

void touchStartCondition()
{
    touchRelease(PIN_TP_SDA);
    touchRelease(PIN_TP_SCL);
    delayMicroseconds(5);
    touchDriveLow(PIN_TP_SDA);
    delayMicroseconds(5);
    touchDriveLow(PIN_TP_SCL);
}

void touchStopCondition()
{
    touchDriveLow(PIN_TP_SDA);
    delayMicroseconds(5);
    touchRelease(PIN_TP_SCL);
    delayMicroseconds(5);
    touchRelease(PIN_TP_SDA);
    delayMicroseconds(5);
}

bool touchWriteByte(uint8_t value)
{
    for (uint8_t bit = 0; bit < 8; bit++) {
        touchDriveLow(PIN_TP_SCL);
        if (value & 0x80) {
            touchRelease(PIN_TP_SDA);
        }
        else {
            touchDriveLow(PIN_TP_SDA);
        }
        delayMicroseconds(5);
        touchRelease(PIN_TP_SCL);
        delayMicroseconds(5);
        touchDriveLow(PIN_TP_SCL);
        value <<= 1;
    }

    touchRelease(PIN_TP_SDA);
    delayMicroseconds(5);
    touchRelease(PIN_TP_SCL);
    delayMicroseconds(5);
    bool acknowledged = digitalRead(PIN_TP_SDA) == LOW;
    touchDriveLow(PIN_TP_SCL);
    return acknowledged;
}

uint8_t touchReadByte()
{
    uint8_t value = 0;
    touchRelease(PIN_TP_SDA);

    for (uint8_t bit = 0; bit < 8; bit++) {
        touchDriveLow(PIN_TP_SCL);
        delayMicroseconds(5);
        touchRelease(PIN_TP_SCL);
        delayMicroseconds(5);
        value = static_cast<uint8_t>((value << 1) | digitalRead(PIN_TP_SDA));
    }

    touchDriveLow(PIN_TP_SCL);
    touchRelease(PIN_TP_SDA);
    touchRelease(PIN_TP_SCL);
    delayMicroseconds(5);
    touchDriveLow(PIN_TP_SCL);
    return value;
}

}

Display::Display():
    _bus(NULL)
  , _panel(NULL)
  , _gfx(NULL)
  , _currentPage(PAGE_O2)
  , _touchAvailable(false)
  , _touchPressed(false)
  , _longPressFired(false)
  , _tapMoved(false)
  , _showResetConfirmation(false)
  , _showBrightnessSettings(false)
  , _brightnessSliderDragging(false)
  , _backlightPercent(100)
  , _touchStartedAt(0)
  , _resetConfirmationStartedAt(0)
  , _touchStartX(0)
  , _touchStartY(0)
{
}

void Display::begin()
{
    _bus = new Arduino_ESP32SPI(TFT_DC, TFT_CS, TFT_SCK, TFT_MOSI, TFT_MISO);

    _panel = new Arduino_GC9A01(_bus, TFT_RST, 2 /* rotation */, true /* IPS */);
    _gfx = new Arduino_Canvas(240, 240, _panel);

    uint8_t savedBacklightPercent = MAX_BACKLIGHT_PERCENT;
    Preferences preferences;
    if (!preferences.begin("O2Cal", true)) {
        Serial.println("Backlight settings could not be loaded");
    }
    else {
        savedBacklightPercent = preferences.getUChar(
            "Backlight", MAX_BACKLIGHT_PERCENT);
        preferences.end();
    }

    if (savedBacklightPercent < MIN_BACKLIGHT_PERCENT) {
        savedBacklightPercent = MIN_BACKLIGHT_PERCENT;
    }
    else if (savedBacklightPercent > MAX_BACKLIGHT_PERCENT) {
        savedBacklightPercent = MAX_BACKLIGHT_PERCENT;
    }
    savedBacklightPercent = MIN_BACKLIGHT_PERCENT
        + ((savedBacklightPercent - MIN_BACKLIGHT_PERCENT
            + BACKLIGHT_STEP_PERCENT / 2) / BACKLIGHT_STEP_PERCENT)
        * BACKLIGHT_STEP_PERCENT;
    _backlightPercent = savedBacklightPercent;

    pinMode(TFT_BL, OUTPUT);
    analogWriteFrequency(TFT_BL, BACKLIGHT_PWM_FREQUENCY);
    analogWriteResolution(TFT_BL, BACKLIGHT_PWM_RESOLUTION);
    setBacklightPercent(_backlightPercent);

    if (not(_gfx->begin(40000000))) {
        Serial.println("GFX begin failed");
    }

    playStartupAnimation();

    pinMode(PIN_TP_RST, OUTPUT);
    digitalWrite(PIN_TP_RST, LOW);
    delay(5);
    digitalWrite(PIN_TP_RST, HIGH);
    pinMode(PIN_TP_INT, INPUT_PULLUP);
    touchRelease(PIN_TP_SDA);
    touchRelease(PIN_TP_SCL);
    delay(50);

    uint8_t touchCount;
    _touchAvailable = readTouchRegister(TOUCH_FINGER_COUNT_REGISTER, touchCount);
    if (!_touchAvailable) {
        Serial.println("CST816 touch controller not responding");
    }
}

void
Display::printCurrentPage(float cellVoltage, float o2Value, bool calibrated,
                          uint8_t batteryPercent, bool hasO2Extremes,
                          float minimumO2, float maximumO2,
                          bool cellVoltageInExpectedAirRange)
{
    switch (_currentPage) {
        case PAGE_INFO:
            printInfoPage(cellVoltage, o2Value, calibrated, batteryPercent,
                          cellVoltageInExpectedAirRange);
            break;
        case PAGE_WARNING:
            printDisclaimerPage(batteryPercent);
            break;
        case PAGE_O2:
        default:
            printO2Page(o2Value, calibrated, batteryPercent, hasO2Extremes,
                        minimumO2, maximumO2,
                        calibrated && !cellVoltageInExpectedAirRange);
            break;
    }
}

void
Display::printO2Page(float o2Value, bool calibrated, uint8_t batteryPercent,
                     bool hasO2Extremes, float minimumO2, float maximumO2,
                     bool o2ValueUncertain)
{
    _gfx->fillScreen(BACKGROUND);
    drawBatteryIcon(batteryPercent);
    drawAirQualityGauge(o2Value, calibrated);

    String value;
    if (calibrated) {
        if (o2Value < 0.0F) {
            o2Value = 0.0F;
        }
        if (o2Value > 100.0F) {
            o2Value = 100.0F;
        }
        value = String(o2Value, 1);
    }
    else {
        value = "--.-";
    }

    const int16_t digitWidth = 40;
    const int16_t digitHeight = 100;
    const int16_t digitGap = 4;
    const int16_t numberToPercentGap = 8;
    const int16_t percentWidth = 12;
    const int16_t digitY = (240 - digitHeight) / 2;
    const uint16_t valueColor = o2ValueUncertain
                              ? RGB565(230, 170, 55)
                              : RGB565(255, 255, 255);

    int16_t digitCount = value.length();
    int16_t decimalIndex = value.indexOf('.');
    if (decimalIndex >= 0) {
        digitCount--;
    }

    int16_t numberWidth = digitCount * digitWidth
                        + (digitCount - 1) * digitGap
                        + (decimalIndex >= 0 ? 12 : 0);
    int16_t totalWidth = numberWidth + numberToPercentGap + percentWidth;
    int16_t x = (240 - totalWidth) / 2;
    int16_t percentCenterX = x + numberWidth + numberToPercentGap
                           + percentWidth / 2;

    for (int16_t i = 0; i < value.length(); i++) {
        char character = value.charAt(i);
        if (character == '.') {
            drawSevenSegmentDecimal(x + 2, digitY, digitHeight, valueColor);
            x += 12;
        }
        else {
            drawSevenSegmentDigit(character, x, digitY, digitWidth, digitHeight,
                                  valueColor);
            x += digitWidth + digitGap;
        }
    }

    _gfx->setTextColor(o2ValueUncertain ? valueColor : RGB565(150, 150, 150));
    _gfx->setTextSize(2);
    _gfx->printCenterText("%", percentCenterX, digitY + digitHeight - 8);

    String extremesLabel = "MIN ";
    extremesLabel += calibrated && hasO2Extremes ? String(minimumO2, 1) : String("--.-");
    extremesLabel += "%   MAX ";
    extremesLabel += calibrated && hasO2Extremes ? String(maximumO2, 1) : String("--.-");
    extremesLabel += "%";
    _gfx->setTextColor(RGB565(155, 155, 155));
    _gfx->setTextSize(1);
    _gfx->printCenterText(extremesLabel, 120, 190);

    drawPageIndicators(PAGE_O2);

    _gfx->flush();
}

void
Display::printInfoPage(float cellVoltage, float o2Value, bool calibrated,
                       uint8_t batteryPercent, bool cellVoltageInExpectedAirRange)
{
    _gfx->fillScreen(BACKGROUND);
    drawBatteryIcon(batteryPercent);

    if (_showBrightnessSettings) {
        drawBrightnessSettingsPage();
        return;
    }

    drawAirQualityGauge(o2Value, calibrated);

    _gfx->setTextColor(RGB565(255, 255, 255));
    _gfx->setTextSize(3);
    String voltageLabel = String(cellVoltage, 2);
    voltageLabel += " mV";
    _gfx->printCenterText(voltageLabel, 120, 62);

    String oxygenLabel = "O2: ";
    oxygenLabel += calibrated ? String(o2Value, 1) : String("--.-");
    oxygenLabel += "%";
    _gfx->setTextColor(calibrated && !cellVoltageInExpectedAirRange
                       ? RGB565(230, 170, 55)
                       : RGB565(210, 210, 210));
    _gfx->setTextSize(2);
    _gfx->printCenterText(oxygenLabel, 120, 99);

    if (calibrated && !cellVoltageInExpectedAirRange) {
        _gfx->setTextColor(RGB565(220, 55, 55));
        _gfx->setTextSize(1);
        _gfx->printCenterText("DEFAUT CELLULE O2", 120, 124);
    }

    drawButton(BRIGHTNESS_BUTTON_X, BRIGHTNESS_BUTTON_Y,
               BRIGHTNESS_BUTTON_WIDTH, BRIGHTNESS_BUTTON_HEIGHT,
               "LUMINOSITE", RGB565(125, 160, 205));
    drawButton(RESET_BUTTON_X, INFO_BUTTON_Y, INFO_BUTTON_WIDTH,
               INFO_BUTTON_HEIGHT, "RESET MIN/MAX", RGB565(150, 165, 185));
    drawButton(CALIBRATE_BUTTON_X, INFO_BUTTON_Y, INFO_BUTTON_WIDTH,
               INFO_BUTTON_HEIGHT, "CALIBRER", RGB565(95, 180, 115));
    drawPageIndicators(PAGE_INFO);

    if (_showResetConfirmation) {
        if (millis() - _resetConfirmationStartedAt < 2000) {
            _gfx->fillRoundRect(28, 92, 184, 56, 8, RGB565(12, 18, 22));
            _gfx->drawRoundRect(28, 92, 184, 56, 8, RGB565(95, 180, 115));
            _gfx->setTextColor(RGB565(235, 235, 235));
            _gfx->setTextSize(2);
            _gfx->printCenterText("MIN/MAX", 120, 110);
            _gfx->setTextSize(1);
            _gfx->printCenterText("RESET EFFECTUE", 120, 132);
        }
        else {
            _showResetConfirmation = false;
        }
    }

    _gfx->flush();
}

void
Display::drawBrightnessSettingsPage()
{
    _gfx->setTextColor(RGB565(205, 205, 205));
    _gfx->setTextSize(2);
    _gfx->printCenterText("LUMINOSITE", 120, 74);

    drawBrightnessSlider();
    drawButton(BRIGHTNESS_BACK_BUTTON_X, BRIGHTNESS_BACK_BUTTON_Y,
               INFO_BUTTON_WIDTH, INFO_BUTTON_HEIGHT, "RETOUR",
               RGB565(150, 165, 185));
    drawPageIndicators(PAGE_INFO);
    _gfx->flush();
}

void
Display::showCalibrationInstructionsPage(uint8_t batteryPercent)
{
    _gfx->fillScreen(BACKGROUND);
    drawBatteryIcon(batteryPercent);

    _gfx->setTextColor(RGB565(205, 205, 205));
    _gfx->setTextSize(2);
    _gfx->printCenterText("CALIBRATION", 120, 62);

    _gfx->setTextColor(RGB565(235, 235, 235));
    _gfx->setTextSize(1);
    _gfx->printCenterText("Calibrer avant d'etre sous terre", 120, 120);

    drawButton(RESET_BUTTON_X, INFO_BUTTON_Y, INFO_BUTTON_WIDTH,
               INFO_BUTTON_HEIGHT, "ANNULER", RGB565(205, 105, 95));
    drawButton(CALIBRATE_BUTTON_X, INFO_BUTTON_Y, INFO_BUTTON_WIDTH,
               INFO_BUTTON_HEIGHT, "OK", RGB565(95, 180, 115));
    _gfx->flush();
}

void
Display::printDisclaimerPage(uint8_t batteryPercent)
{
    _gfx->fillScreen(BACKGROUND);
    drawBatteryIcon(batteryPercent);

    _gfx->setTextColor(RGB565(220, 55, 55));
    _gfx->setTextSize(2);
    _gfx->printCenterText("AVERTISSEMENT", 120, 58);

    _gfx->setTextColor(RGB565(220, 220, 220));
    _gfx->setTextSize(1);
    _gfx->printCenterText("Mesure uniquement le taux d'O2", 120, 101);
    _gfx->printCenterText("Ne detecte pas les autres gaz", 120, 122);
    _gfx->printCenterText("ni les contaminants.", 120, 141);
    _gfx->printCenterText("Un taux normal en O2 ne garantit", 120, 164);
    _gfx->printCenterText("pas une atmosphere sans danger.", 120, 184);

    drawPageIndicators(PAGE_WARNING);
    _gfx->flush();
}

void
Display::drawButton(int16_t x, int16_t y, int16_t width, int16_t height,
                    const char* label, uint16_t color)
{
    _gfx->fillRoundRect(x, y, width, height, 7, RGB565(18, 25, 30));
    _gfx->drawRoundRect(x, y, width, height, 7, color);
    _gfx->setTextColor(color);
    _gfx->setTextSize(1);
    _gfx->printCenterText(label, x + width / 2, y + height / 2);
}

void
Display::drawBrightnessSlider()
{
    String label = "LUMINOSITE ";
    label += String(static_cast<unsigned int>(_backlightPercent));
    label += "%";
    _gfx->setTextColor(RGB565(190, 190, 190));
    _gfx->setTextSize(1);
    _gfx->printCenterText(label, 120, 104);

    uint16_t thumbX = BACKLIGHT_TRACK_X
        + (static_cast<uint16_t>(_backlightPercent - MIN_BACKLIGHT_PERCENT)
           / BACKLIGHT_STEP_PERCENT) * BACKLIGHT_TRACK_WIDTH
        / BACKLIGHT_STEP_COUNT;
    int16_t fillWidth = thumbX - BACKLIGHT_TRACK_X;
    _gfx->drawRoundRect(BACKLIGHT_TRACK_X, BACKLIGHT_TRACK_Y,
                        BACKLIGHT_TRACK_WIDTH, BACKLIGHT_TRACK_HEIGHT,
                        BACKLIGHT_TRACK_HEIGHT / 2, RGB565(90, 90, 90));
    if (fillWidth > 0) {
        _gfx->fillRoundRect(BACKLIGHT_TRACK_X, BACKLIGHT_TRACK_Y,
                            fillWidth, BACKLIGHT_TRACK_HEIGHT,
                            BACKLIGHT_TRACK_HEIGHT / 2,
                            RGB565(95, 180, 115));
    }
    _gfx->fillCircle(thumbX,
                     BACKLIGHT_TRACK_Y + BACKLIGHT_TRACK_HEIGHT / 2,
                     6, RGB565(230, 230, 230));
}

void
Display::setBacklightPercent(uint8_t percent)
{
    if (percent < MIN_BACKLIGHT_PERCENT) {
        percent = MIN_BACKLIGHT_PERCENT;
    }
    else if (percent > MAX_BACKLIGHT_PERCENT) {
        percent = MAX_BACKLIGHT_PERCENT;
    }

    percent = MIN_BACKLIGHT_PERCENT
        + ((percent - MIN_BACKLIGHT_PERCENT + BACKLIGHT_STEP_PERCENT / 2)
           / BACKLIGHT_STEP_PERCENT) * BACKLIGHT_STEP_PERCENT;
    bool changed = percent != _backlightPercent;
    _backlightPercent = percent;
    uint16_t duty = (static_cast<uint16_t>(percent) * 255 + 50) / 100;
    analogWrite(TFT_BL, duty);

    if (!changed) {
        return;
    }

    Preferences preferences;
    if (!preferences.begin("O2Cal", false)) {
        Serial.println("Backlight settings could not be saved");
        return;
    }
    size_t written = preferences.putUChar("Backlight", percent);
    preferences.end();
    if (written != sizeof(percent)) {
        Serial.println("Backlight settings could not be saved");
    }
}

bool
Display::pollBrightnessSlider()
{
    if (!_touchAvailable) {
        return false;
    }

    uint8_t touchCount;
    if (!readTouchRegister(TOUCH_FINGER_COUNT_REGISTER, touchCount)) {
        Serial.println("CST816 touch read failed");
        _touchAvailable = false;
        return false;
    }

    bool touched = (touchCount & 0x0F) != 0;
    if (!touched) {
        if (!_brightnessSliderDragging) {
            return false;
        }
        _brightnessSliderDragging = false;
        _touchPressed = false;
        _longPressFired = false;
        _tapMoved = false;
        return true;
    }

    uint16_t x;
    uint16_t y;
    if (!readTouchCoordinates(x, y)) {
        Serial.println("CST816 touch coordinate read failed");
        _touchAvailable = false;
        return false;
    }

    if (!_brightnessSliderDragging) {
        if (x < BACKLIGHT_TRACK_X - 8
            || x >= BACKLIGHT_TRACK_X + BACKLIGHT_TRACK_WIDTH + 8
            || y < BACKLIGHT_TRACK_Y - 6
            || y >= BACKLIGHT_TRACK_Y + BACKLIGHT_TRACK_HEIGHT + 6) {
            return false;
        }
        _brightnessSliderDragging = true;
        _touchPressed = true;
        _longPressFired = true;
        _tapMoved = true;
        _touchStartedAt = millis();
        _touchStartX = x;
        _touchStartY = y;
    }

    int16_t position = static_cast<int16_t>(x) - BACKLIGHT_TRACK_X;
    if (position < 0) {
        position = 0;
    }
    else if (position > BACKLIGHT_TRACK_WIDTH) {
        position = BACKLIGHT_TRACK_WIDTH;
    }

    uint8_t step = (position * BACKLIGHT_STEP_COUNT + BACKLIGHT_TRACK_WIDTH / 2)
                 / BACKLIGHT_TRACK_WIDTH;
    uint8_t percent = MIN_BACKLIGHT_PERCENT + step * BACKLIGHT_STEP_PERCENT;
    setBacklightPercent(percent);
    return true;
}

Display::InfoPageAction
Display::pollInfoPageAction()
{
    if (_showBrightnessSettings) {
        if (pollBrightnessSlider()) {
            return INFO_PAGE_BRIGHTNESS_SETTINGS_HANDLED;
        }

        uint16_t x;
        uint16_t y;
        if (pollTap(x, y)
            && x >= BRIGHTNESS_BACK_BUTTON_X
            && x < BRIGHTNESS_BACK_BUTTON_X + INFO_BUTTON_WIDTH
            && y >= BRIGHTNESS_BACK_BUTTON_Y
            && y < BRIGHTNESS_BACK_BUTTON_Y + INFO_BUTTON_HEIGHT) {
            _showBrightnessSettings = false;
        }
        return INFO_PAGE_BRIGHTNESS_SETTINGS_HANDLED;
    }

    uint16_t x;
    uint16_t y;
    bool tapped = pollTap(x, y);
    if (_touchPressed && !_longPressFired && !_tapMoved
        && _touchStartX >= BRIGHTNESS_BUTTON_X
        && _touchStartX < BRIGHTNESS_BUTTON_X + BRIGHTNESS_BUTTON_WIDTH
        && _touchStartY >= BRIGHTNESS_BUTTON_Y
        && _touchStartY < BRIGHTNESS_BUTTON_Y + BRIGHTNESS_BUTTON_HEIGHT) {
        _showBrightnessSettings = true;
        _longPressFired = true;
        _tapMoved = true;
        return INFO_PAGE_BRIGHTNESS_SETTINGS_HANDLED;
    }

    if (!tapped) {
        return INFO_PAGE_NO_ACTION;
    }

    if (y < INFO_BUTTON_Y || y >= INFO_BUTTON_Y + INFO_BUTTON_HEIGHT) {
        return INFO_PAGE_NO_ACTION;
    }

    if (x >= RESET_BUTTON_X && x < RESET_BUTTON_X + INFO_BUTTON_WIDTH) {
        _resetConfirmationStartedAt = millis();
        _showResetConfirmation = true;
        return INFO_PAGE_RESET_MIN_MAX;
    }
    if (x >= CALIBRATE_BUTTON_X
        && x < CALIBRATE_BUTTON_X + INFO_BUTTON_WIDTH) {
        return INFO_PAGE_CALIBRATE;
    }

    return INFO_PAGE_NO_ACTION;
}

Display::CalibrationConfirmationAction
Display::pollCalibrationConfirmationAction()
{
    uint16_t x;
    uint16_t y;
    if (!pollTap(x, y) || y < INFO_BUTTON_Y
        || y >= INFO_BUTTON_Y + INFO_BUTTON_HEIGHT) {
        return CALIBRATION_CONFIRMATION_NO_ACTION;
    }

    if (x >= RESET_BUTTON_X && x < RESET_BUTTON_X + INFO_BUTTON_WIDTH) {
        return CALIBRATION_CONFIRMATION_CANCEL;
    }
    if (x >= CALIBRATE_BUTTON_X
        && x < CALIBRATE_BUTTON_X + INFO_BUTTON_WIDTH) {
        return CALIBRATION_CONFIRMATION_OK;
    }

    return CALIBRATION_CONFIRMATION_NO_ACTION;
}

bool
Display::pollCalibrationCancelButton()
{
    uint16_t x;
    uint16_t y;
    return pollTap(x, y)
        && x >= CALIBRATION_CANCEL_BUTTON_X
        && x < CALIBRATION_CANCEL_BUTTON_X + CALIBRATION_CANCEL_BUTTON_WIDTH
        && y >= CALIBRATION_CANCEL_BUTTON_Y
        && y < CALIBRATION_CANCEL_BUTTON_Y + CALIBRATION_CANCEL_BUTTON_HEIGHT;
}

Display::TouchAction
Display::pollTouch(TouchContext context)
{
    switch (context) {
        case TOUCH_PAGE_NAVIGATION:
            if (_currentPage == PAGE_INFO) {
                InfoPageAction action = pollInfoPageAction();
                if (action == INFO_PAGE_RESET_MIN_MAX) {
                    return TOUCH_ACTION_RESET_MIN_MAX;
                }
                if (action == INFO_PAGE_CALIBRATE) {
                    return TOUCH_ACTION_START_CALIBRATION;
                }
                if (action == INFO_PAGE_BRIGHTNESS_SETTINGS_HANDLED) {
                    return TOUCH_ACTION_NONE;
                }
            }

            if (_showBrightnessSettings) {
                return TOUCH_ACTION_NONE;
            }

            {
                SwipeDirection direction = pollSwipe();
                uint8_t page = static_cast<uint8_t>(_currentPage);
                if (direction == SWIPE_LEFT) {
                    _currentPage = static_cast<Page>((page + 1) % PAGE_COUNT);
                }
                else if (direction == SWIPE_RIGHT) {
                    _currentPage = static_cast<Page>(
                        (page + PAGE_COUNT - 1) % PAGE_COUNT);
                }
            }
            return TOUCH_ACTION_NONE;

        case TOUCH_CALIBRATION_CONFIRMATION: {
            CalibrationConfirmationAction action
                = pollCalibrationConfirmationAction();
            if (action == CALIBRATION_CONFIRMATION_CANCEL) {
                return TOUCH_ACTION_CANCEL_CALIBRATION;
            }
            if (action == CALIBRATION_CONFIRMATION_OK) {
                return TOUCH_ACTION_CONFIRM_CALIBRATION;
            }
            return TOUCH_ACTION_NONE;
        }

        case TOUCH_CALIBRATION_PROGRESS:
            return pollCalibrationCancelButton()
                 ? TOUCH_ACTION_CANCEL_CALIBRATION
                 : TOUCH_ACTION_NONE;
    }

    return TOUCH_ACTION_NONE;
}

bool
Display::pollTap(uint16_t& x, uint16_t& y)
{
    if (!_touchAvailable) {
        return false;
    }

    uint8_t touchCount;
    if (!readTouchRegister(TOUCH_FINGER_COUNT_REGISTER, touchCount)) {
        Serial.println("CST816 touch read failed");
        _touchAvailable = false;
        return false;
    }

    if ((touchCount & 0x0F) != 0) {
        uint16_t touchX;
        uint16_t touchY;
        if (!readTouchCoordinates(touchX, touchY)) {
            Serial.println("CST816 touch coordinate read failed");
            _touchAvailable = false;
            return false;
        }

        if (!_touchPressed) {
            _touchPressed = true;
            _touchStartedAt = millis();
            _longPressFired = false;
            _tapMoved = false;
            _touchStartX = touchX;
            _touchStartY = touchY;
        }
        else {
            int16_t deltaX = static_cast<int16_t>(touchX) - _touchStartX;
            int16_t deltaY = static_cast<int16_t>(touchY) - _touchStartY;
            int16_t absoluteDeltaX = deltaX < 0 ? -deltaX : deltaX;
            int16_t absoluteDeltaY = deltaY < 0 ? -deltaY : deltaY;
            if (absoluteDeltaX >= SWIPE_DISTANCE
                || absoluteDeltaY >= SWIPE_DISTANCE) {
                _tapMoved = true;
            }
        }
        return false;
    }

    bool tap = _touchPressed
            && !_longPressFired
            && !_tapMoved
            && millis() - _touchStartedAt < LONG_PRESS_DURATION_MS;
    if (tap) {
        x = _touchStartX;
        y = _touchStartY;
    }
    _touchPressed = false;
    _longPressFired = false;
    _tapMoved = false;
    return tap;
}

void
Display::showCalibrationPage(float cellVoltage, const char* status,
                             uint8_t stabilityPercent, uint8_t batteryPercent,
                             bool voltageOutOfRange, bool cancellable)
{
    _gfx->fillScreen(BACKGROUND);
    drawBatteryIcon(batteryPercent);

    _gfx->setTextColor(RGB565(150, 150, 150));
    _gfx->setTextSize(2);
    _gfx->printCenterText("CALIBRATION", 120, 56);

    _gfx->setTextColor(RGB565(255, 255, 255));
    _gfx->setTextSize(3);
    String voltageLabel = String(cellVoltage, 2);
    voltageLabel += " mV";
    _gfx->printCenterText(voltageLabel, 120, 98);

    _gfx->setTextColor(RGB565(205, 205, 205));
    _gfx->setTextSize(1);
    _gfx->printCenterText(status, 120, 138);
    if (voltageOutOfRange) {
        _gfx->setTextColor(RGB565(220, 55, 55));
        _gfx->printCenterText("ATTENTION: TENSION HORS PLAGE", 120, 153);
    }

    const int16_t progressX = 30;
    const int16_t progressY = 162;
    const int16_t progressWidth = 180;
    const int16_t progressHeight = 12;
    if (stabilityPercent > 100) {
        stabilityPercent = 100;
    }
    _gfx->drawRect(progressX, progressY, progressWidth, progressHeight,
                   RGB565(100, 100, 100));
    int16_t fillWidth = (progressWidth - 4) * stabilityPercent / 100;
    if (fillWidth > 0) {
        _gfx->fillRect(progressX + 2, progressY + 2, fillWidth,
                       progressHeight - 4, RGB565(95, 165, 115));
    }

    if (cancellable) {
        drawButton(CALIBRATION_CANCEL_BUTTON_X, CALIBRATION_CANCEL_BUTTON_Y,
                   CALIBRATION_CANCEL_BUTTON_WIDTH,
                   CALIBRATION_CANCEL_BUTTON_HEIGHT, "ANNULER",
                   RGB565(205, 105, 95));
    }
    _gfx->flush();
}

Display::SwipeDirection
Display::pollSwipe()
{
    if (!_touchAvailable) {
        return SWIPE_NONE;
    }

    uint8_t touchCount;
    if (!readTouchRegister(TOUCH_FINGER_COUNT_REGISTER, touchCount)) {
        Serial.println("CST816 touch read failed");
        _touchAvailable = false;
        return SWIPE_NONE;
    }

    if ((touchCount & 0x0F) != 0) {
        uint16_t x;
        uint16_t y;
        if (!readTouchCoordinates(x, y)) {
            Serial.println("CST816 touch coordinate read failed");
            _touchAvailable = false;
            return SWIPE_NONE;
        }

        if (!_touchPressed) {
            _touchPressed = true;
            _touchStartedAt = millis();
            _longPressFired = false;
            _tapMoved = false;
            _touchStartX = x;
            _touchStartY = y;
            return SWIPE_NONE;
        }

        int16_t deltaX = static_cast<int16_t>(x) - _touchStartX;
        int16_t deltaY = static_cast<int16_t>(y) - _touchStartY;
        int16_t absoluteDeltaX = deltaX < 0 ? -deltaX : deltaX;
        int16_t absoluteDeltaY = deltaY < 0 ? -deltaY : deltaY;

        if (!_longPressFired
            && absoluteDeltaX >= SWIPE_DISTANCE
            && absoluteDeltaX > absoluteDeltaY) {
            _longPressFired = true;
            return deltaX < 0 ? SWIPE_LEFT : SWIPE_RIGHT;
        }

        return SWIPE_NONE;
    }

    _touchPressed = false;
    _longPressFired = false;
    _tapMoved = false;
    return SWIPE_NONE;
}

bool
Display::readTouchRegister(uint8_t reg, uint8_t& value)
{
    touchStartCondition();
    if (!touchWriteByte(TOUCH_I2C_ADDRESS << 1) || !touchWriteByte(reg)) {
        touchStopCondition();
        return false;
    }

    touchStartCondition();
    if (!touchWriteByte((TOUCH_I2C_ADDRESS << 1) | 1)) {
        touchStopCondition();
        return false;
    }

    value = touchReadByte();
    touchStopCondition();
    return true;
}

bool
Display::readTouchCoordinates(uint16_t& x, uint16_t& y)
{
    uint8_t xHigh;
    uint8_t xLow;
    uint8_t yHigh;
    uint8_t yLow;

    if (!readTouchRegister(TOUCH_X_HIGH_REGISTER, xHigh)
        || !readTouchRegister(TOUCH_X_LOW_REGISTER, xLow)
        || !readTouchRegister(TOUCH_Y_HIGH_REGISTER, yHigh)
        || !readTouchRegister(TOUCH_Y_LOW_REGISTER, yLow)) {
        return false;
    }

    uint16_t touchX = (static_cast<uint16_t>(xHigh & 0x0F) << 8) | xLow;
    uint16_t touchY = (static_cast<uint16_t>(yHigh & 0x0F) << 8) | yLow;
    if (touchX >= BOOT_LOGO_W || touchY >= BOOT_LOGO_H) {
        Serial.println("CST816 touch coordinate out of range");
        return false;
    }

    // The panel uses rotation 2, so convert touch points to display coordinates.
    x = BOOT_LOGO_W - 1 - touchX;
    y = BOOT_LOGO_H - 1 - touchY;
    return true;
}

void
Display::drawSevenSegmentDigit(char digit, int16_t x, int16_t y,
                               int16_t width, int16_t height, uint16_t color)
{
    uint8_t segments = 0;

    switch (digit) {
        case '0': segments = 0b00111111; break;
        case '1': segments = 0b00000110; break;
        case '2': segments = 0b01011011; break;
        case '3': segments = 0b01001111; break;
        case '4': segments = 0b01100110; break;
        case '5': segments = 0b01101101; break;
        case '6': segments = 0b01111101; break;
        case '7': segments = 0b00000111; break;
        case '8': segments = 0b01111111; break;
        case '9': segments = 0b01101111; break;
        case '-': segments = 0b01000000; break;
        default:  segments = 0; break;
    }

    for (uint8_t segment = 0; segment < 7; segment++) {
        if (segments & (1 << segment)) {
            drawSevenSegment(static_cast<char>('A' + segment),
                             x, y, width, height, color);
        }
    }
}

void
Display::drawSevenSegment(char segment, int16_t x, int16_t y,
                          int16_t width, int16_t height, uint16_t color)
{
    const int16_t thickness = 10;
    const int16_t gap = 2;
    const int16_t middle = height / 2;
    const int16_t verticalHeight = middle - (3 * thickness) / 2 - 2 * gap;

    switch (segment) {
        case 'A':
            _gfx->fillRoundRect(x + thickness / 2, y,
                                width - thickness, thickness,
                                thickness / 2, color);
            break;
        case 'B':
            _gfx->fillRoundRect(x + width - thickness, y + thickness + gap,
                                thickness, verticalHeight,
                                thickness / 2, color);
            break;
        case 'C':
            _gfx->fillRoundRect(x + width - thickness,
                                y + middle + thickness / 2 + gap,
                                thickness, verticalHeight,
                                thickness / 2, color);
            break;
        case 'D':
            _gfx->fillRoundRect(x + thickness / 2, y + height - thickness,
                                width - thickness, thickness,
                                thickness / 2, color);
            break;
        case 'E':
            _gfx->fillRoundRect(x, y + middle + thickness / 2 + gap,
                                thickness, verticalHeight,
                                thickness / 2, color);
            break;
        case 'F':
            _gfx->fillRoundRect(x, y + thickness + gap,
                                thickness, verticalHeight,
                                thickness / 2, color);
            break;
        case 'G':
            _gfx->fillRoundRect(x + thickness / 2, y + middle - thickness / 2,
                                width - thickness, thickness,
                                thickness / 2, color);
            break;
    }
}

void
Display::drawSevenSegmentDecimal(int16_t x, int16_t y, int16_t height,
                                 uint16_t color)
{
    _gfx->fillRoundRect(x, y + height - 10, 8, 8, 4, color);
}

void
Display::drawBatteryIcon(uint8_t batteryPercent)
{
    const int16_t bodyWidth = 40;
    const int16_t bodyHeight = 22;
    const int16_t terminalWidth = 4;
    const int16_t terminalHeight = 10;
    const int16_t x = (240 - bodyWidth - terminalWidth) / 2;
    const int16_t y = 18;
    const int16_t padding = 2;
    uint16_t indicatorColor;

    if (batteryPercent < 20) {
        indicatorColor = RGB565(205, 85, 75);
    }
    else if (batteryPercent < 60) {
        indicatorColor = RGB565(205, 160, 65);
    }
    else {
        indicatorColor = RGB565(95, 165, 115);
    }

    if (batteryPercent > 100) {
        batteryPercent = 100;
    }

    const int16_t innerWidth = bodyWidth - padding * 2;
    const int16_t innerHeight = bodyHeight - padding * 2;
    int16_t fillWidth = innerWidth * batteryPercent / 100;

    if (fillWidth > 0) {
        _gfx->fillRect(x + padding, y + padding, fillWidth, innerHeight, indicatorColor);
    }

    _gfx->drawRect(x, y, bodyWidth, bodyHeight, indicatorColor);
    _gfx->fillRect(x + bodyWidth, y + (bodyHeight - terminalHeight) / 2,
                   terminalWidth, terminalHeight, indicatorColor);

    String chargeLabel = String(static_cast<unsigned int>(batteryPercent));
    chargeLabel += "%";
    _gfx->setTextColor(indicatorColor);
    _gfx->setTextSize(1);
    _gfx->printCenterText(chargeLabel,
                          x + bodyWidth + terminalWidth + 18,
                          y + bodyHeight / 2);
}

void
Display::drawAirQualityGauge(float o2Value, bool calibrated)
{
    const int16_t center = 120;
    const int16_t outerRadius = 118;
    const int16_t innerRadius = 114;
    const float fullScale = 21.0F;
    const float startAngle = 150.0F;
    const float sweepAngle = 240.0F;
    const uint16_t trackColor = RGB565(45, 45, 45);

    _gfx->fillArc(center, center, outerRadius, innerRadius,
                  startAngle, startAngle + sweepAngle, trackColor);

    if (!calibrated || o2Value < 0.0F) {
        return;
    }

    uint16_t gaugeColor;
    if (o2Value <= 16.0F) {
        gaugeColor = RGB565(220, 55, 55);
    }
    else if (o2Value < 19.5F) {
        gaugeColor = RGB565(230, 155, 45);
    }
    else {
        gaugeColor = RGB565(75, 180, 95);
    }

    if (o2Value > fullScale) {
        o2Value = fullScale;
    }

    float endAngle = startAngle + (o2Value / fullScale) * sweepAngle;
    if (endAngle > startAngle) {
        _gfx->fillArc(center, center, outerRadius, innerRadius,
                      startAngle, endAngle, gaugeColor);
    }
}

void
Display::drawPageIndicators(uint8_t activePage)
{
    const int16_t radius = 4;
    const int16_t centerGap = 16;
    const int16_t firstCenterX = 120 - centerGap;
    const int16_t centerY = 218;

    for (uint8_t page = 0; page < 3; page++) {
        int16_t centerX = firstCenterX + page * centerGap;
        bool active = page == activePage;
        uint16_t iconColor = active ? RGB565(190, 190, 190)
                                    : RGB565(100, 100, 100);

        if (active) {
            _gfx->fillCircle(centerX, centerY, radius, iconColor);
        }
        else {
            _gfx->drawCircle(centerX, centerY, radius, iconColor);
        }
    }
}

void
Display::playStartupAnimation()
{
    const uint8_t frameCount = 40;
    const unsigned long frameDuration = 50;
    const unsigned long animationStartedAt = millis();
    const uint16_t backgroundColor = RGB565(5, 6, 8);
    const int16_t centerX = BOOT_LOGO_W / 2;
    const int16_t centerY = BOOT_LOGO_H / 2;

    for (uint8_t frame = 0; frame < frameCount; frame++) {
        uint16_t logoSize = 24
                          + (BOOT_LOGO_W - 24) * (frame + 1) / frameCount;
        _gfx->fillScreen(backgroundColor);
        _gfx->drawCircle(centerX, centerY, 116, RGB565(48, 37, 31));
        _gfx->drawCircle(centerX, centerY, 88, RGB565(38, 31, 28));
        _gfx->drawCircle(centerX, centerY, 60, RGB565(30, 26, 25));
        _gfx->drawCircle(centerX, centerY, 32, RGB565(23, 22, 23));
        drawScaledBootLogo(logoSize);
        _gfx->flush();

        unsigned long elapsedAtFrameEnd = (frame + 1) * frameDuration;
        while (millis() - animationStartedAt < elapsedAtFrameEnd) {
            delay(1);
        }
    }

    delay(2000);
}

void
Display::drawScaledBootLogo(uint16_t size)
{
    const int16_t offsetX = (BOOT_LOGO_W - size) / 2;
    const int16_t offsetY = (BOOT_LOGO_H - size) / 2;

    _gfx->startWrite();
    for (uint16_t y = 0; y < size; y++) {
        const int16_t dy = static_cast<int16_t>(2 * y + 1) - size;
        uint16_t sourceY = static_cast<uint32_t>(y) * BOOT_LOGO_H / size;
        for (uint16_t x = 0; x < size; x++) {
            const int16_t dx = static_cast<int16_t>(2 * x + 1) - size;
            if (static_cast<int32_t>(dx) * dx
                + static_cast<int32_t>(dy) * dy
                > static_cast<int32_t>(size) * size) {
                continue;
            }

            uint16_t sourceX = static_cast<uint32_t>(x) * BOOT_LOGO_W / size;
            uint16_t color = bootLogo[sourceY * BOOT_LOGO_W + sourceX];
            _gfx->writePixel(offsetX + x, offsetY + y, color);
        }
    }
    _gfx->endWrite();
}