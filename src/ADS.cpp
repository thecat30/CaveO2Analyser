#include <ADS.h>

ADS::ADS() :
      _ads()
    , _calibrated(false)
    , _cellCoefficient(0)
    , _preferences()
{
}

void ADS::begin()
{
    Wire.begin(PIN_ADS_SDA, PIN_ADS_SCL, 400000);

    if (! _ads.begin(0x48, &Wire)) {
        Serial.println("ADS1115 begin failed");
    }

    _ads.setDataRate(RATE_ADS1115_32SPS);

    _preferences.begin("O2Cal", false);

    _cellCoefficient = _preferences.getFloat("CellCoefficient", 0.0F);
    _calibrated = _cellCoefficient > 0.0F;
}

float
ADS::getCellVoltage()
{
    _ads.setGain(GAIN_SIXTEEN);

    return _ads.readADC_Differential_0_1() * 0.0078125F;
}

uint8_t
ADS::getBatteryPercent()
{
    _ads.setGain(GAIN_ONE);

    float batteryVoltage = _ads.computeVolts(_ads.readADC_SingleEnded(2)) * 2.0F;
    float percent = (batteryVoltage - 3.3F) * (100.0F / (4.2F - 3.3F));

    if (percent < 0.0F) {
        percent = 0.0F;
    }
    else if (percent > 100.0F) {
        percent = 100.0F;
    }

    return static_cast<uint8_t>(percent + 0.5F);
}

bool
ADS::calibrateCell()
{
    Serial.println("Calibration");
    float currentMV = 0;
    
    for (size_t i = 0; i < 20; i++) {
        currentMV += getCellVoltage();
        delay(10);
    }

    currentMV = currentMV / 20;

    if (currentMV <= 0.0F) {
        Serial.println("Calibration failed: invalid cell voltage");
        return false;
    }

    Serial.print("Cell voltage: ");
    Serial.println(currentMV);

    float cellCoefficient = 20.9F / currentMV;

    Serial.print("Cell coefficient: ");
    Serial.println(cellCoefficient);

    if (_preferences.putFloat("CellCoefficient", cellCoefficient) != sizeof(cellCoefficient)) {
        Serial.println("Calibration failed: could not save cell coefficient");
        return false;
    }

    _cellCoefficient = cellCoefficient;
    _calibrated = true;
    return true;
}

float
ADS::getO2Value()
{
    float mv = getCellVoltage();

    return mv * _cellCoefficient;
}

bool
ADS::isCellCalibrated()
{
    return _calibrated;
}