#include <Display.h>

Display::Display():
    _bus(NULL)
  , _panel(NULL)
  , _gfx(NULL)
{
}

void Display::begin()
{
    _bus = new Arduino_ESP32SPI(TFT_DC, TFT_CS, TFT_SCK, TFT_MOSI, TFT_MISO);

    _panel = new Arduino_GC9A01(_bus, TFT_RST, 2 /* rotation */, true /* IPS */);
    _gfx = new Arduino_Canvas(240, 240, _panel);

    pinMode(TFT_BL, OUTPUT);
    digitalWrite(TFT_BL, HIGH);

    if (not(_gfx->begin(40000000))) {
        Serial.println("GFX begin failed");
    }

    _gfx->draw16bitRGBBitmap(0, 0, bootLogo, 240, 240);
    _gfx->flush();
}

void
Display::printO2Page(float o2Value, bool calibrated, uint8_t batteryPercent)
{
    _gfx->fillScreen(BACKGROUND);
    drawBatteryIcon(batteryPercent);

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
            drawSevenSegmentDecimal(x + 2, digitY, digitHeight);
            x += 12;
        }
        else {
            drawSevenSegmentDigit(character, x, digitY, digitWidth, digitHeight);
            x += digitWidth + digitGap;
        }
    }

    _gfx->setTextColor(RGB565(150, 150, 150));
    _gfx->setTextSize(2);
    _gfx->printCenterText("%", percentCenterX, digitY + digitHeight - 8);

    _gfx->flush();
}

void
Display::drawSevenSegmentDigit(char digit, int16_t x, int16_t y,
                               int16_t width, int16_t height)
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

    uint16_t activeColor = RGB565(255, 255, 255);

    for (uint8_t segment = 0; segment < 7; segment++) {
        if (segments & (1 << segment)) {
            drawSevenSegment(static_cast<char>('A' + segment),
                             x, y, width, height, activeColor);
        }
    }
}

void
Display::drawSevenSegment(char segment, int16_t x, int16_t y,
                          int16_t width, int16_t height, uint16_t color)
{
    const int16_t thickness = 8;
    const int16_t middle = height / 2;

    switch (segment) {
        case 'A':
            _gfx->fillRoundRect(x + thickness / 2, y,
                                width - thickness, thickness,
                                thickness / 2, color);
            break;
        case 'B':
            _gfx->fillRoundRect(x + width - thickness, y + thickness / 2,
                                thickness, middle - thickness,
                                thickness / 2, color);
            break;
        case 'C':
            _gfx->fillRoundRect(x + width - thickness, y + middle + thickness / 2,
                                thickness, middle - thickness,
                                thickness / 2, color);
            break;
        case 'D':
            _gfx->fillRoundRect(x + thickness / 2, y + height - thickness,
                                width - thickness, thickness,
                                thickness / 2, color);
            break;
        case 'E':
            _gfx->fillRoundRect(x, y + middle + thickness / 2,
                                thickness, middle - thickness,
                                thickness / 2, color);
            break;
        case 'F':
            _gfx->fillRoundRect(x, y + thickness / 2,
                                thickness, middle - thickness,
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
Display::drawSevenSegmentDecimal(int16_t x, int16_t y, int16_t height)
{
    _gfx->fillRoundRect(x, y + height - 10, 8, 8, 4, RGB565(255, 255, 255));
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