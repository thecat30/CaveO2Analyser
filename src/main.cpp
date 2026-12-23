#include <ADS.h>
#include <Display.h>

ADS& getAds();

namespace {

enum CalibrationMode {
    CALIBRATION_IDLE,
    CALIBRATION_CONFIRMATION,
    CALIBRATION_WAITING,
    CALIBRATION_RESULT
};

const unsigned long BATTERY_UPDATE_INTERVAL_MS = 1000;
const unsigned long DISPLAY_UPDATE_INTERVAL_MS = 100;

CalibrationMode calibrationMode = CALIBRATION_IDLE;
bool showInfoPage = false;
unsigned long calibrationResultUntil = 0;
ADS::CalibrationStatus calibrationStatus = ADS::CALIBRATION_IDLE;
uint8_t batteryPercent = 0;
unsigned long lastBatteryUpdate = 0;
unsigned long lastDisplayUpdate = 0;
bool batteryReadingInitialized = false;
bool displayInitialized = false;

void updateBatteryIfDue()
{
    unsigned long now = millis();
    if (!batteryReadingInitialized
        || now - lastBatteryUpdate >= BATTERY_UPDATE_INTERVAL_MS) {
        batteryPercent = getAds().getBatteryPercent();
        lastBatteryUpdate = millis();
        batteryReadingInitialized = true;
    }
}

bool displayUpdateDue()
{
    unsigned long now = millis();
    if (!displayInitialized
        || now - lastDisplayUpdate >= DISPLAY_UPDATE_INTERVAL_MS) {
        lastDisplayUpdate = now;
        displayInitialized = true;
        return true;
    }
    return false;
}

void startCalibration()
{
    calibrationMode = CALIBRATION_WAITING;
    getAds().startCalibration();
}

const char* calibrationStatusText(ADS::CalibrationStatus status)
{
    switch (status) {
        case ADS::CALIBRATION_WAITING: return "Lecture des mesures";
        case ADS::CALIBRATION_STABLE: return "Valeur stable";
        case ADS::CALIBRATION_UNSTABLE: return "Valeur instable";
        case ADS::CALIBRATION_SUCCEEDED: return "Calibration reussie";
        case ADS::CALIBRATION_FAILED: return "Echec calibration";
        case ADS::CALIBRATION_CANCELLED: return "Annulee";
        case ADS::CALIBRATION_TIMED_OUT: return "Instable - annulee";
        default: return "";
    }
}

bool calibrationIsFinished(ADS::CalibrationStatus status)
{
    return status == ADS::CALIBRATION_SUCCEEDED
        || status == ADS::CALIBRATION_FAILED
        || status == ADS::CALIBRATION_CANCELLED
        || status == ADS::CALIBRATION_TIMED_OUT;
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
}

void loop() {
  if (calibrationMode == CALIBRATION_IDLE) {
    if (showInfoPage) {
      Display::InfoPageAction action = getDisplay().pollInfoPageAction();
      if (action == Display::INFO_PAGE_RESET_MIN_MAX) {
        getAds().resetO2Extremes();
      }
      else if (action == Display::INFO_PAGE_CALIBRATE) {
        calibrationMode = CALIBRATION_CONFIRMATION;
      }
    }

    if (getDisplay().pollSwipe()) {
      showInfoPage = !showInfoPage;
    }
  }

  if (calibrationMode == CALIBRATION_CONFIRMATION) {
    Display::CalibrationConfirmationAction action
        = getDisplay().pollCalibrationConfirmationAction();
    if (action == Display::CALIBRATION_CONFIRMATION_CANCEL) {
      calibrationMode = CALIBRATION_IDLE;
    }
    else if (action == Display::CALIBRATION_CONFIRMATION_OK) {
      startCalibration();
    }

    updateBatteryIfDue();
    if (calibrationMode == CALIBRATION_CONFIRMATION && displayUpdateDue()) {
      getDisplay().showCalibrationInstructionsPage(batteryPercent);
    }
    return;
  }

  if (calibrationMode == CALIBRATION_WAITING) {
    if (getDisplay().pollCalibrationCancelButton()) {
      getAds().cancelCalibration();
      calibrationStatus = ADS::CALIBRATION_CANCELLED;
    }
    else {
      calibrationStatus = getAds().updateCalibration();
    }

    if (calibrationIsFinished(calibrationStatus)) {
      calibrationMode = CALIBRATION_RESULT;
      calibrationResultUntil = millis() + 1800;
    }

    updateBatteryIfDue();
    if (displayUpdateDue()) {
      getDisplay().showCalibrationPage(getAds().getCalibrationCellVoltage(),
                                       calibrationStatusText(calibrationStatus),
                                       getAds().getCalibrationProgress(),
                                       batteryPercent,
                                       getAds().isCalibrationVoltageOutOfExpectedAirRange(),
                                       !calibrationIsFinished(calibrationStatus));
    }
    return;
  }

  if (calibrationMode == CALIBRATION_RESULT) {
    updateBatteryIfDue();
    if (displayUpdateDue()) {
      getDisplay().showCalibrationPage(getAds().getCalibrationCellVoltage(),
                                       calibrationStatusText(calibrationStatus),
                                       getAds().getCalibrationProgress(),
                                       batteryPercent,
                                       calibrationStatus != ADS::CALIBRATION_CANCELLED
                                       && getAds().isCalibrationVoltageOutOfExpectedAirRange(),
                                       false);
    }
    if (millis() >= calibrationResultUntil) {
      calibrationMode = CALIBRATION_IDLE;
    }
    return;
  }

  float o2Value = getAds().getO2Value();
  float cellVoltage = getAds().getAverageCellVoltage();
  bool calibrated = getAds().isCellCalibrated();
  updateBatteryIfDue();

  if (displayUpdateDue()) {
    if (showInfoPage) {
      getDisplay().printInfoPage(cellVoltage, o2Value, calibrated, batteryPercent,
                                 getAds().isCellVoltageInExpectedAirRange());
    }
    else {
      getDisplay().printO2Page(o2Value, calibrated, batteryPercent,
                               getAds().hasO2Extremes(),
                               getAds().getMinimumO2Value(),
                               getAds().getMaximumO2Value(),
                               calibrated
                               && !getAds().isCellVoltageInExpectedAirRange());
    }
  }
}