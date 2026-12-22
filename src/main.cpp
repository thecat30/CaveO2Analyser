#include <ADS.h>
#include <Display.h>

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
  float o2Value = 0;

  for (size_t i = 0; i < 10; i++) {
    o2Value += getAds().getO2Value();
  }

  o2Value = o2Value / 10;

  Serial.println(getAds().getCellVoltage());
  Serial.println(o2Value);

  getDisplay().printO2Page(o2Value, getAds().isCellCalibrated(),
                           getAds().getBatteryPercent());

  delay(500);
}