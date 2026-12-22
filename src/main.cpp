#include <ADS.h>
#include <Display.h>

namespace {

enum CalibrationMode {
    CALIBRATION_IDLE,
    CALIBRATION_WAITING,
    CALIBRATION_RESULT
};

const uint8_t CALIBRATION_WINDOW_SIZE = 10;
const unsigned long CALIBRATION_STABLE_DURATION_MS = 2000;
const unsigned long CALIBRATION_TIMEOUT_MS = 20000;

CalibrationMode calibrationMode = CALIBRATION_IDLE;
bool showInfoPage = false;
float calibrationSamples[CALIBRATION_WINDOW_SIZE] = {};
uint8_t calibrationSampleCount = 0;
uint8_t calibrationSampleIndex = 0;
unsigned long calibrationStartedAt = 0;
unsigned long calibrationStableSince = 0;
unsigned long calibrationResultUntil = 0;
float calibrationCellVoltage = 0.0F;
uint8_t calibrationProgress = 0;
const char* calibrationResult = "";

void startCalibration()
{
    calibrationMode = CALIBRATION_WAITING;
    calibrationSampleCount = 0;
    calibrationSampleIndex = 0;
    calibrationStartedAt = millis();
    calibrationStableSince = 0;
    calibrationCellVoltage = 0.0F;
    calibrationProgress = 0;
    Serial.println("Calibration stability check started");
}

void finishCalibration(bool succeeded, const char* result)
{
    calibrationMode = CALIBRATION_RESULT;
    calibrationResult = result;
    calibrationResultUntil = millis() + 1800;
    calibrationProgress = succeeded ? 100 : 0;
}

}

ADS& getAds()
{
    static ADS instance;
    return instance;
}

Display& getDisplay()
{
    static Display instance;
    return instance;
}

void setup() {
    Serial.begin(115200);

    getAds().begin();
    getDisplay().begin();

    //getAds().calibrateCell();
}

void loop() {
  if (calibrationMode == CALIBRATION_IDLE) {
    if (getDisplay().pollShortPress()) {
      showInfoPage = !showInfoPage;
    }

    if (showInfoPage && getDisplay().pollLongPress()) {
      startCalibration();
    }
  }

  if (calibrationMode == CALIBRATION_WAITING) {
    const char* status = "Lecture des mesures";

    if (getDisplay().pollShortPress()) {
      finishCalibration(false, "Annulee");
    }
    else {
      calibrationCellVoltage = getAds().getCellVoltage();
      calibrationSamples[calibrationSampleIndex] = calibrationCellVoltage;
      calibrationSampleIndex = (calibrationSampleIndex + 1) % CALIBRATION_WINDOW_SIZE;
      if (calibrationSampleCount < CALIBRATION_WINDOW_SIZE) {
        calibrationSampleCount++;
      }

      if (calibrationSampleCount == CALIBRATION_WINDOW_SIZE) {
        float minimum = calibrationSamples[0];
        float maximum = calibrationSamples[0];
        float sum = 0.0F;

        for (uint8_t i = 0; i < CALIBRATION_WINDOW_SIZE; i++) {
          float sample = calibrationSamples[i];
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
          if (calibrationStableSince == 0) {
            calibrationStableSince = now;
          }

          unsigned long stableDuration = now - calibrationStableSince;
          calibrationProgress = stableDuration >= CALIBRATION_STABLE_DURATION_MS
                              ? 100
                              : stableDuration * 100 / CALIBRATION_STABLE_DURATION_MS;
          status = "Valeur stable";

          if (stableDuration >= CALIBRATION_STABLE_DURATION_MS) {
            bool succeeded = getAds().calibrateCell();
            finishCalibration(succeeded,
                              succeeded ? "Calibration reussie" : "Echec calibration");
          }
        }
        else {
          calibrationStableSince = 0;
          calibrationProgress = 0;
          status = "Valeur instable";
        }
      }

      if (calibrationMode == CALIBRATION_WAITING
          && millis() - calibrationStartedAt >= CALIBRATION_TIMEOUT_MS) {
        finishCalibration(false, "Instable - annulee");
      }
    }

    if (calibrationMode == CALIBRATION_WAITING) {
      getDisplay().showCalibrationPage(calibrationCellVoltage, status,
                                       calibrationProgress,
                                       getAds().getBatteryPercent());
    }
    else {
      getDisplay().showCalibrationPage(calibrationCellVoltage, calibrationResult,
                                       calibrationProgress,
                                       getAds().getBatteryPercent());
    }
    delay(100);
    return;
  }

  if (calibrationMode == CALIBRATION_RESULT) {
    getDisplay().showCalibrationPage(calibrationCellVoltage, calibrationResult,
                                     calibrationProgress,
                                     getAds().getBatteryPercent());
    if (millis() >= calibrationResultUntil) {
      calibrationMode = CALIBRATION_IDLE;
    }
    delay(100);
    return;
  }

  float o2Value = 0;

  for (size_t i = 0; i < 10; i++) {
    o2Value += getAds().getO2Value();
  }

  o2Value = o2Value / 10;

  float cellVoltage = getAds().getCellVoltage();
  Serial.println(cellVoltage);
  Serial.println(o2Value);

  uint8_t batteryPercent = getAds().getBatteryPercent();
  if (showInfoPage) {
    getDisplay().printInfoPage(cellVoltage, o2Value, getAds().isCellCalibrated(),
                               batteryPercent);
  }
  else {
    getDisplay().printO2Page(o2Value, getAds().isCellCalibrated(), batteryPercent);
  }
}