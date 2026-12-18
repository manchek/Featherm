
#include <Arduino.h>
#include <ESP8266WiFi.h>

#include <NVConfig.h>

#include "Platform.h"
#include "Sysstats.h"

DOW::Bus dow_bus;
SHT40::Sensor sht;
char mac_string[20] = { 0 };

static unsigned long uptime = 0;        // time since boot in seconds
static bool red_output = false;

void logf( const char *fmt, ... )
{
#if SERDEBUG
    char buf[256];
    va_list ap;
    snprintf(buf, sizeof(buf), "[%ld] ", uptime);
    Serial.print(buf);
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    Serial.println(buf);
#endif
}

void writef( const char *fmt, ... )
{
    char buf[256];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    Serial.print(buf);
}

void redLED( bool onoff ) {
    if (onoff) {
        digitalWrite(RED_PIN, LOW);
        pinMode(RED_PIN, OUTPUT);
        red_output = true;
    } else {
        pinMode(RED_PIN, INPUT);
        digitalWrite(RED_PIN, HIGH);
        red_output = false;
    }
}

void blueLED( bool onoff ) {
    if (onoff) {
        digitalWrite(BLUE_PIN, LOW);
    } else {
        digitalWrite(BLUE_PIN, HIGH);
    }
}

bool redButton() {
    if (red_output) {
        pinMode(RED_PIN, INPUT);
        delay(1);
    }
    bool x = digitalRead(RED_PIN) ? false : true;
    if (red_output) {
        pinMode(RED_PIN, OUTPUT);
    }
    return x;
}

int getUptime() {
    return uptime;
}

int getSN() {
    unsigned int sn = NVConfig.get1h();
    return sn;
}

void platformSetup( const char *version ) {
#if SERDEBUG
    Serial.begin(115200);
    while (!Serial) {
        ; // wait for serial port to connect. Needed for Leonardo only
    }
#endif
    pinMode(DIGITAL_PIN, INPUT);
    pinMode(BLUE_PIN, OUTPUT);
    redLED(false);
    blueLED(false);
    pinMode(ULTRA_TRIG, OUTPUT);
    pinMode(ULTRA_ECHO, INPUT);
    digitalWrite(ULTRA_TRIG, LOW);
    delay(500);
    logf("Setup begin %s", version);
    sysstats.version = version;
    uint8_t mac[6];
    WiFi.macAddress(mac);
    snprintf(mac_string, sizeof(mac_string), "%02x%02x%02x%02x%02x%02x",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    sysstats.set_id(mac_string);
    sysstats.serial = NVConfig.get1h();
    sysstats.set_devname(NVConfig.get("devname"));
    DOW::initialize(dow_bus);
    Wire.begin(4, 5);
    sysstats.sht_addr = 0;
    if (!sht.initialize(SHT40_DEVICE_ADDR1))
        sht.initialize(SHT40_DEVICE_ADDR2);
#if SERDEBUG
    if (sht.isError()) {
        logf("SHT40 Error : %s", sht.getError());
    }
    SHT40::IDstring id;
    sht.getID(id);
    sysstats.sht_addr = sht.getAddr();
    logf("SHT40 addr %d id %s", sysstats.sht_addr, id);
    logf("Setup done");
#endif
}

void platformPoll() {
    static unsigned long oldmillis = 0; // used with millis() to count uptime
    static int button_time = -1;        // detect button press

    unsigned long mdelta = millis() - oldmillis;
    unsigned long delta = mdelta / 1000;
    uptime += delta;
    oldmillis += delta * 1000;
    sysstats.uptime = uptime;

    if (button_time >= 0) {
        if (redButton()) {
            if (uptime - button_time == 2) {
                logf("Button hold");
                button_time -= 1;
                buttonHold();
            }
        } else {
            logf("Button release at %d", uptime);
            button_time = -1;
        }

    } else {
        if (redButton()) {
            button_time = uptime;
            logf("Button press at %d", button_time);
        }
    }
}

long readUltrasonic() {
    digitalWrite(ULTRA_TRIG, HIGH);
    delayMicroseconds(10);
    digitalWrite(ULTRA_TRIG, LOW);
    long p = pulseIn(ULTRA_ECHO, HIGH, 20000);
    return p;
}

float readDistance() {
    long samples[9];
    for (int i = 0; i < 9; i++) {
        samples[i] = readUltrasonic();
        delay(70);
    }
    for (int i = 0; i < 8; i++) {
        for (int j = i + 1; j < 9; j++) {
            if (samples[j] < samples[i]) {
                long t = samples[i];
                samples[i] = samples[j];
                samples[j] = t;
            }
        }
    }
    return samples[4] * 1.0e-6 * 340 / 2;
}

int readADC() {
    int v = 0;
    for (int i = 0; i < 10; i++)
        v += analogRead(0);
    v /= 10;
    return v;
}

float currentLoop( int adc ) {
    int c4 = NVConfig.get_int("cl4ma", 0);
    int c20 = NVConfig.get_int("cl20ma", 0);
    if (c4 < 0)
        c4 = 0;
    if (c4 > 1023)
        c4 = 1023;
    if (c20 < 0)
        c20 = 0;
    if (c20 > 1024)
        c20 = 1024;
    if (c20 <= c4)
        c20 = c4 + 1;
    if (adc < c4)
        return 0;
    if (adc > c20)
        return 100;
    return ((float)adc - c4) / (c20 - c4) * 100.;
}
