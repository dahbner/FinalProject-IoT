/**
 * @file main.cpp
 * @brief Board 1 (ventilation): declares its components and runs them.
 *
 * MQ-2 gas sensor, window servo, the ventilation controller (modes and edge
 * rules E1-E3) and the gas indicator LED on D32. The shared setup and loop
 * live in SmartObjectApp.
 */
#include <Arduino.h>

#include "AlarmBuzzer.h"
#include "GasIndicatorLed.h"
#include "GasSensor.h"
#include "SettingsStore.h"
#include "SmartObjectApp.h"
#include "VentilationController.h"
#include "WindowActuator.h"
#include "config_vent.h"
#include "secrets_vent.h"

namespace {

GasSensor gasSensor;
WindowActuator window;
SettingsStore settingsStore;
VentilationController ventilation(gasSensor, window, settingsStore);
AlarmBuzzer buzzer(ventilation);
GasIndicatorLed gasLed(buzzer);

// Add new sensors and actuators of this board here. The controller goes
// after the gas sensor, so each loop decides with the newest reading, and
// the indicator and the buzzer go last, so they follow that decision in the
// same loop. The buzzer goes before the LED, which copies its phase.
DeviceComponent* const components[] = {&gasSensor, &window, &ventilation,
                                       &buzzer,    &gasLed};
constexpr size_t COMPONENT_COUNT = sizeof(components) / sizeof(components[0]);

const SmartObjectApp::Settings settings = {
    secrets::PORTAL_PASSWORD,
    {secrets::AWS_IOT_ENDPOINT, secrets::ROOT_CA, secrets::DEVICE_CERTIFICATE,
     secrets::DEVICE_PRIVATE_KEY, config::board::THING_SUFFIX},
    // GPIO32 is the gas indicator; the connection LED is on D26.
    config::pins::STATUS_LED,
};

SmartObjectApp app(settings, components, COMPONENT_COUNT);

}  // namespace

void setup() {
  app.begin();
}

void loop() {
  app.update(millis());
}
