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
Display::printO2Page(float o2Value, bool calibrated)
{
    _gfx->fillScreen(BACKGROUND);

    if (!calibrated) {
        const int16_t digitWidth = 34;
        const int16_t digitHeight = 76;
        const int16_t y = 82;

        drawSevenSegmentDigit('-', 54, y, digitWidth, digitHeight);
        drawSevenSegmentDigit('-', 96, y, digitWidth, digitHeight);
        drawSevenSegmentDecimal(138, y, digitHeight);
        drawSevenSegmentDigit('-', 144, y, digitWidth, digitHeight);

        _gfx->setTextColor(RGB565_GREEN);
        _gfx->setTextSize(3);
        _gfx->printCenterText("%", 206, 138);
    }
    else {
        if (o2Value < 0.0F) {
            o2Value = 0.0F;
        }
        if (o2Value > 100.0F) {
            o2Value = 100.0F;
        }

        String value = String(o2Value, 1);
        int16_t digitWidth = 34;
        int16_t digitHeight = 76;
        int16_t digitGap = 6;
        int16_t y = 82;
        int16_t digitCount = value.length();
        int16_t decimalIndex = value.indexOf('.');
        if (decimalIndex >= 0) {
            digitCount--;
        }

        int16_t numberWidth = digitCount * digitWidth
                            + (digitCount - 1) * digitGap
                            + (decimalIndex >= 0 ? 12 : 0);
        int16_t x = (240 - numberWidth - 42) / 2;
        int16_t percentCenterX = x + numberWidth + 21;

        for (int16_t i = 0; i < value.length(); i++) {
            char character = value.charAt(i);
            if (character == '.') {
                drawSevenSegmentDecimal(x + 2, y, digitHeight);
                x += 12;
            }
            else {
                drawSevenSegmentDigit(character, x, y, digitWidth, digitHeight);
                x += digitWidth + digitGap;
            }
        }

        _gfx->setTextColor(RGB565_GREEN);
        _gfx->setTextSize(3);
        _gfx->printCenterText("%", percentCenterX, 138);
    }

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

    uint16_t inactiveColor = 0x18C3;
    uint16_t activeColor = RGB565(240, 255, 240);

    for (uint8_t segment = 0; segment < 7; segment++) {
        uint16_t color = (segments & (1 << segment)) ? activeColor : inactiveColor;
        drawSevenSegment(static_cast<char>('A' + segment),
                         x, y, width, height, color);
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
    _gfx->fillRoundRect(x, y + height - 10, 8, 8, 4, RGB565(240, 255, 240));
}