
#include <Arduino.h>
#include <ESP8266WiFi.h>

#include <NVConfig.h>

#include "Platform.h"
#include "StartupDelay.h"
#include "Netmachine.h"

static int starttime = 0;

void startupDelayEnter() {
    logf("Enter StartupDelay Mode");
    starttime = getUptime() + 7;
    redLED(true);
    blueLED(true);
}

void startupDelayPoll() {
    logf("..%d", starttime - getUptime());
    if (getUptime() >= starttime) {
        setMajorMode(2);
        //setMajorMode(3);
    }

    // from the "end of" the old main loop
    if (Serial.available() < 1)
        delay(500);
}

void startupDelayExit() {
    logf("Exit StartupDelay Mode");
    redLED(false);
    blueLED(false);
}

