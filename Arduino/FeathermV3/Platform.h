#ifndef PLATFORM_H
#define PLATFORM_H

#include <DOW.h>
#include <Wire.h>
#include <SHT40.h>

#define SERDEBUG 1

#define SHT40_DEVICE_ADDR1 0x44
#define SHT40_DEVICE_ADDR2 0x45
#define DIGITAL_PIN 13
#define RED_PIN 0
#define BLUE_PIN 2
#define ULTRA_TRIG 15
#define ULTRA_ECHO 16

/**
 * formatted diag logging to serial port.
 */
void logf( const char *fmt, ... );

/**
 * formatted print to serial port.
 * intended for output from interactive commands.
 */
void writef( const char *fmt, ... );

void redLED( bool onoff );

void blueLED( bool onoff );

bool redButton();

void platformSetup( const char *version );

void platformPoll();

long readUltrasonic();
float readDistance();

int readADC();
float currentLoop( int adc );

int getUptime();

int getSN();

extern DOW::Bus dow_bus;
extern SHT40::Sensor sht;
extern char mac_string[20];

/** not really in platform */
void setMajorMode( int newmode );

/** also not really in platform */
void resetConfig();

void reloadConfig();

void buttonHold();

#endif /*PLATFORM_H*/
