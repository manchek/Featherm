#ifndef DOW_H
#define DOW_H

/*
 * DOW - simple Dallas one-wire library for Arduino.
 *
 * taken mainly from my ancient (1998) libdow C library,
 * but simplified and optimized for directly driving I/O pins.
 */

namespace DOW {

/**
 * error syndrome bits
 */
enum {
    DOW_E_SHORTED = 1,
    DOW_E_CRC = 2,
    DOW_E_DS1820 = 4,
};

/**
 * state of a particular one-wire bus, passed to most operations.
 * be sure to initialize/finalize at startup, shutdown.
 */
class Bus {
    char error[64];   // error message from last operation, or empty
    int ebits;        // error syndrome
public:
    bool spu;         // strong pullup enable

    Bus() : spu(false), ebits(0) { error[0] = 0; };
    bool isError() { return error[0] ? true : false; };
    char *getError() { return error; };
    int errorFlags() { return ebits; };
    void clearError() { ebits = 0; error[0] = 0; };
    void setError( int flags, const char *msg );
};

/** ASCII representation of a ROM id */
typedef char ROMstring[17];

/** more computery representation of a ROM id */
struct ROM {
    unsigned char id[8];

    void clear();
    bool isAllOnes();
    bool isAllZeros();
    void toString( ROMstring & );
};

/** state vector used for searchROM() */
struct Search {
    ROM last;
    int rmzt;
    Search() {
        clear();
    };
    void clear() {
        last.clear();
        rmzt = 64;
    };
};

/***********************************************************************
 *  Basic-level functions to read and write the bus
 */

bool
initialize(
    Bus &bus );

void
finalize(
    Bus &bus );

bool
reset(
    Bus &bus,
    int *presence = NULL );

bool
txBit(
    Bus &dev,
    unsigned char bit );

bool
txByte(
    Bus &dev,
    unsigned char byte );

bool
txBytes(
    Bus &dev,
    unsigned char *buf,
    int count );

bool
rxBit(
    Bus &dev,
    unsigned char *bit );

bool
rxByte(
    Bus &dev,
    unsigned char *buf );

bool
rxBytes(
    Bus &dev,
    unsigned char *buf,
    int count );

/**
 * CRC algorithm used for checking ROM ids and other data transfers.
 */
unsigned char
crcBytes(
    unsigned char accum,
    unsigned char *buf,
    int count );

/***********************************************************************
 *  ROM-level functions that apply to all devices
 */

/**
 * send READ ROM command on bus and read ROM value from device.
 * this assumes there is just one device on the bus.
 */
bool
readROM(
    Bus &bus,
    ROM &rom );

/**
 * send MATCH ROM command on bus
 */
bool
matchROM(
    Bus &bus,
    ROM &rom );

/**
 * send SKIP ROM command
 */
bool
skipROM(
    Bus &bus );

/**
 * find the next device on the bus, given current state
 * returns true as long as another device is found.
 */
bool
searchROM(
    Bus &bus,
    Search &state,      /* search state vector */
    ROM &rom );         /* ROM id, if device found */

/***********************************************************************
 *  DS1820 device functions
 */

bool
ds1820ConvertAndWait(
    Bus &bus,
    ROM *rom );

bool
ds1820ReadTemp(
    Bus &bus,
    ROM *rom,
    float &temp );

bool
ds1820ReadScratchpad(
    Bus &bus,
    ROM *rom,
    unsigned char *buf /* [9] */ );

}; // namespace DOW

#endif /*DOW_H*/
