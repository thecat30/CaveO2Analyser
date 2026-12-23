#include <ADS.h>

namespace {

const float AIR_O2_REFERENCE_PERCENT = 20.9F;
const float R22D_MIN_AIR_VOLTAGE_MV = 8.5F;
const float R22D_MAX_AIR_VOLTAGE_MV = 14.0F;

struct BatteryChargePoint {
    float voltage;
    uint8_t percent;
};

// Generic single-cell LiPo open-circuit voltage to state-of-charge estimate.
const BatteryChargePoint LIPO_DISCHARGE_CURVE[] = {
    {3.30F, 0},
    {3.50F, 5},
    {3.60F, 10},
    {3.68F, 20},
    {3.74F, 30},
    {3.79F, 40},
    {3.82F, 50},
    {3.87F, 60},
    {3.92F, 70},
    {3.98F, 80},
    {4.06F, 90},
    {4.20F, 100}
};

uint8_t batteryPercentFromVoltage(float voltage)
{
    const uint8_t pointCount
        = sizeof(LIPO_DISCHARGE_CURVE) / sizeof(LIPO_DISCHARGE_CURVE[0]);

    if (voltage <= LIPO_DISCHARGE_CURVE[0].voltage) {
        return LIPO_DISCHARGE_CURVE[0].percent;
    }
    if (voltage >= LIPO_DISCHARGE_CURVE[pointCount - 1].voltage) {
        return LIPO_DISCHARGE_CURVE[pointCount - 1].percent;
    }

    for (uint8_t i = 1; i < pointCount; i++) {
        const BatteryChargePoint& upper = LIPO_DISCHARGE_CURVE[i];
        if (voltage <= upper.voltage) {
            const BatteryChargePoint& lower = LIPO_DISCHARGE_CURVE[i - 1];
            float ratio = (voltage - lower.voltage)
                        / (upper.voltage - lower.voltage);
            float percent = lower.percent
                          + ratio * (upper.percent - lower.percent);
            return static_cast<uint8_t>(percent + 0.5F);
        }
    }

    return LIPO_DISCHARGE_CURVE[pointCount - 1].percent;
}

}

ADS::ADS() :
      _ads()
    , _calibrated(false)
    , _cellCoefficient(0)
    , _preferences()
    , _calibrationSamples{}
    , _calibrationSampleCount(0)
    , _calibrationSampleIndex(0)
    , _calibrationStartedAt(0)
    , _calibrationStableSince(0)
    , _calibrationCellVoltage(0.0F)
    , _calibrationProgress(0)
    , _cellVoltageSamples{}
    , _cellVoltageSampleCount(0)
    , _cellVoltageSampleIndex(0)
    , _averageCellVoltage(0.0F)
    , _hasO2Extremes(false)
    , _minimumO2(0.0F)
    , _maximumO2(0.0F)
    , _calibrationStatus(CALIBRATION_IDLE)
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

float
ADS::getAverageCellVoltage() const
{
    return _averageCellVoltage;
}

uint8_t
ADS::getBatteryPercent()
{
    _ads.setGain(GAIN_ONE);

    float batteryVoltage = _ads.computeVolts(_ads.readADC_SingleEnded(2)) * 2.0F;
    return batteryPercentFromVoltage(batteryVoltage);
}

void
ADS::startCalibration()
{
    Serial.println("Calibration");
    _calibrationSampleCount = 0;
    _calibrationSampleIndex = 0;
    _calibrationStartedAt = millis();
    _calibrationStableSince = 0;
    _calibrationCellVoltage = 0.0F;
    _calibrationProgress = 0;
    _calibrationStatus = CALIBRATION_WAITING;
}

ADS::CalibrationStatus
ADS::updateCalibration()
{
    const unsigned long stableDurationRequired = 2000;
    const unsigned long calibrationTimeout = 20000;

    if (_calibrationStatus != CALIBRATION_WAITING
        && _calibrationStatus != CALIBRATION_STABLE
        && _calibrationStatus != CALIBRATION_UNSTABLE) {
        return _calibrationStatus;
    }

    _calibrationCellVoltage = getCellVoltage();
    _calibrationSamples[_calibrationSampleIndex] = _calibrationCellVoltage;
    _calibrationSampleIndex = (_calibrationSampleIndex + 1) % CALIBRATION_WINDOW_SIZE;
    if (_calibrationSampleCount < CALIBRATION_WINDOW_SIZE) {
        _calibrationSampleCount++;
    }

    _calibrationStatus = CALIBRATION_WAITING;

    if (_calibrationSampleCount == CALIBRATION_WINDOW_SIZE) {
        float minimum = _calibrationSamples[0];
        float maximum = _calibrationSamples[0];
        float sum = 0.0F;

        for (uint8_t i = 0; i < CALIBRATION_WINDOW_SIZE; i++) {
            float sample = _calibrationSamples[i];
            if (sample < minimum) {
                minimum = sample;
            }
            if (sample > maximum) {
                maximum = sample;
            }
            sum += sample;
        }

        float average = sum / CALIBRATION_WINDOW_SIZE;
        float allowedVariation = average * 0.03F;
        if (allowedVariation < 0.25F) {
            allowedVariation = 0.25F;
        }

        if (maximum - minimum <= allowedVariation) {
            unsigned long now = millis();
            if (_calibrationStableSince == 0) {
                _calibrationStableSince = now;
            }

            unsigned long stableDuration = now - _calibrationStableSince;
            _calibrationProgress = stableDuration >= stableDurationRequired
                                 ? 100
                                 : stableDuration * 100 / stableDurationRequired;
            _calibrationCellVoltage = average;
            _calibrationStatus = CALIBRATION_STABLE;

            if (stableDuration >= stableDurationRequired) {
                if (average <= 0.0F) {
                    Serial.println("Calibration failed: invalid cell voltage");
                    _calibrationStatus = CALIBRATION_FAILED;
                }
                else {
                    float cellCoefficient = AIR_O2_REFERENCE_PERCENT / average;
                    Serial.print("Cell coefficient: ");
                    Serial.println(cellCoefficient);

                    if (_preferences.putFloat("CellCoefficient", cellCoefficient)
                        != sizeof(cellCoefficient)) {
                        Serial.println("Calibration failed: could not save cell coefficient");
                        _calibrationStatus = CALIBRATION_FAILED;
                    }
                    else {
                        _cellCoefficient = cellCoefficient;
                        _calibrated = true;
                        resetO2Extremes();
                        _calibrationStatus = CALIBRATION_SUCCEEDED;
                    }
                }
            }
        }
        else {
            _calibrationStableSince = 0;
            _calibrationProgress = 0;
            _calibrationStatus = CALIBRATION_UNSTABLE;
        }
    }

    if ((_calibrationStatus == CALIBRATION_WAITING
         || _calibrationStatus == CALIBRATION_STABLE
         || _calibrationStatus == CALIBRATION_UNSTABLE)
        && millis() - _calibrationStartedAt >= calibrationTimeout) {
        _calibrationStatus = CALIBRATION_TIMED_OUT;
        _calibrationProgress = 0;
    }

    return _calibrationStatus;
}

void
ADS::cancelCalibration()
{
    if (_calibrationStatus == CALIBRATION_WAITING
        || _calibrationStatus == CALIBRATION_STABLE
        || _calibrationStatus == CALIBRATION_UNSTABLE) {
        _calibrationStatus = CALIBRATION_CANCELLED;
        _calibrationProgress = 0;
    }
}

float
ADS::getCalibrationCellVoltage() const
{
    return _calibrationCellVoltage;
}

uint8_t
ADS::getCalibrationProgress() const
{
    return _calibrationProgress;
}

float
ADS::getO2Value()
{
    float cellVoltage = getCellVoltage();
    _cellVoltageSamples[_cellVoltageSampleIndex] = cellVoltage;
    _cellVoltageSampleIndex = (_cellVoltageSampleIndex + 1) % CALIBRATION_WINDOW_SIZE;
    if (_cellVoltageSampleCount < CALIBRATION_WINDOW_SIZE) {
        _cellVoltageSampleCount++;
    }

    float sum = 0.0F;
    for (uint8_t i = 0; i < _cellVoltageSampleCount; i++) {
        sum += _cellVoltageSamples[i];
    }
    _averageCellVoltage = sum / _cellVoltageSampleCount;

    float o2Value = _averageCellVoltage * _cellCoefficient;
    if (_calibrated) {
        if (!_hasO2Extremes) {
            _minimumO2 = o2Value;
            _maximumO2 = o2Value;
            _hasO2Extremes = true;
        }
        else {
            if (o2Value < _minimumO2) {
                _minimumO2 = o2Value;
            }
            if (o2Value > _maximumO2) {
                _maximumO2 = o2Value;
            }
        }
    }

    return o2Value;
}

bool
ADS::hasO2Extremes() const
{
    return _hasO2Extremes;
}

float
ADS::getMinimumO2Value() const
{
    return _minimumO2;
}

float
ADS::getMaximumO2Value() const
{
    return _maximumO2;
}

void
ADS::resetO2Extremes()
{
    _hasO2Extremes = false;
    _minimumO2 = 0.0F;
    _maximumO2 = 0.0F;
}

bool
ADS::isCellCalibrated()
{
    return _calibrated;
}

bool
ADS::isCellVoltageInExpectedAirRange() const
{
    if (!_calibrated || _cellCoefficient <= 0.0F) {
        return false;
    }

    float calibrationVoltage = AIR_O2_REFERENCE_PERCENT / _cellCoefficient;
    return calibrationVoltage >= R22D_MIN_AIR_VOLTAGE_MV
        && calibrationVoltage <= R22D_MAX_AIR_VOLTAGE_MV;
}

bool
ADS::isCalibrationVoltageOutOfExpectedAirRange() const
{
    return _calibrationSampleCount > 0
        && (_calibrationCellVoltage < R22D_MIN_AIR_VOLTAGE_MV
            || _calibrationCellVoltage > R22D_MAX_AIR_VOLTAGE_MV);
}