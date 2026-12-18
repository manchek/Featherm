
#include <Arduino.h>

#include "DOW.h"
#include "dow_devices.h"

namespace DOW {

/*
 * unfortunately these are constants due to speed. digitalWrite(N) is faster than (x).
 * tempted to make it a parameter and have big switch cases to utilize constants.
 * there wouldn't have to be tooo many.
 */
#define ONE_WIRE_PIN      12    // one-wire data
#define STRONG_PULLUP_PIN 14    // low to enable drive

/**
 * enable strong pullup on data line.
 * triggered by next txByte command and persists until disablePullup.
 */
static void
enablePullup(
    Bus &bus )
{
    bus.spu = true;
    //digitalWrite(STRONG_PULLUP_PIN, LOW);
}

static void
disablePullup(
    Bus &bus )
{
    bus.spu = false;
    digitalWrite(STRONG_PULLUP_PIN, HIGH);
}

void Bus::setError(
    int flags,
    const char *msg )
{
    ebits |= flags;
    error[0] = 0;
    strncat(error, msg, sizeof(error) - 1);
    error[sizeof(error) - 1] = 0;
}

void
ROM::toString(
    ROMstring &s )
{
    for (int i = 0; i < 8; i++)
        snprintf(&s[i * 2], 3, "%02X", 0xff & id[i]);
}

void
ROM::clear()
{
    memset(id, 0, sizeof(id));
}

bool
ROM::isAllOnes()
{
    return ((id[0] & id[1] & id[2] & id[3] & id[4] & id[5] & id[6] & id[7]) == 0xff)
           ? true : false;
}

bool
ROM::isAllZeros()
{
    return (id[0] | id[1] | id[2] | id[3] | id[4] | id[5] | id[6] | id[7])
           ? false : true;
}

bool
initialize(
    Bus &bus )
{
    // set these up before driving pins
    digitalWrite(ONE_WIRE_PIN, HIGH);
    digitalWrite(STRONG_PULLUP_PIN, HIGH); // off
    pinMode(ONE_WIRE_PIN, OUTPUT);
    pinMode(STRONG_PULLUP_PIN, OUTPUT);
    // and then again after. is this necessary?
    digitalWrite(ONE_WIRE_PIN, HIGH);
    digitalWrite(STRONG_PULLUP_PIN, HIGH);
    bus.spu = false;
    return true;
}

void
finalize(
    Bus &bus )
{
}

bool
reset(
    Bus &bus,
    int *presence )
{
    digitalWrite(ONE_WIRE_PIN, LOW);
    delayMicroseconds(500);
    digitalWrite(ONE_WIRE_PIN, HIGH);
    delayMicroseconds(5);
    pinMode(ONE_WIRE_PIN, INPUT);
    delayMicroseconds(70);
    int x = digitalRead(ONE_WIRE_PIN);
    delayMicroseconds(430);
    digitalWrite(ONE_WIRE_PIN, HIGH);
    pinMode(ONE_WIRE_PIN, OUTPUT);
    if (presence)
        *presence = x ? 0 : 1;
    return true;
}

bool
txBit(
    Bus &dev,
    unsigned char bit )
{
    if (bit) {
        digitalWrite(ONE_WIRE_PIN, LOW);
        delayMicroseconds(1);
        digitalWrite(ONE_WIRE_PIN, HIGH);
        delayMicroseconds(65);
    } else {
        digitalWrite(ONE_WIRE_PIN, LOW);
        delayMicroseconds(60);
        digitalWrite(ONE_WIRE_PIN, HIGH);
        delayMicroseconds(5);
    }
    return true;
}

bool
txByte(
    Bus &dev,
    unsigned char byte )
{
    if (dev.spu)
        digitalWrite(STRONG_PULLUP_PIN, HIGH);
    for (int i = 0; i < 8; i++) {
        bool enspu = (i == 7) && dev.spu;
        if (byte & 1) {
            digitalWrite(ONE_WIRE_PIN, LOW);
            delayMicroseconds(2);
            digitalWrite(ONE_WIRE_PIN, HIGH);
            if (enspu)
                digitalWrite(STRONG_PULLUP_PIN, LOW);
            delayMicroseconds(67);
        } else {
            digitalWrite(ONE_WIRE_PIN, LOW);
            delayMicroseconds(60);
            digitalWrite(ONE_WIRE_PIN, HIGH);
            if (enspu)
                digitalWrite(STRONG_PULLUP_PIN, LOW);
            delayMicroseconds(5);
        }
        byte >>= 1;
    }
    return true;
}

bool
txBytes(
    Bus &dev,
    unsigned char *buf,
    int count )
{
    for (int i = 0; i < count; i++)
        txByte(dev, buf[i]);
    return true;
}

bool
rxBit(
    Bus &dev,
    unsigned char *bit )
{
    digitalWrite(ONE_WIRE_PIN, LOW);
    delayMicroseconds(1);
    pinMode(ONE_WIRE_PIN, INPUT);
    delayMicroseconds(15);
    int x = digitalRead(ONE_WIRE_PIN);
    delayMicroseconds(50);
    digitalWrite(ONE_WIRE_PIN, HIGH);
    pinMode(ONE_WIRE_PIN, OUTPUT);
    delayMicroseconds(1);
    *bit = x;
    return true;
}

bool
rxByte(
    Bus &dev,
    unsigned char *buf )
{
    unsigned char v = 0;
    for (int i = 0; i < 8; i++) {
        digitalWrite(ONE_WIRE_PIN, LOW);
        delayMicroseconds(1);
        pinMode(ONE_WIRE_PIN, INPUT);
        delayMicroseconds(15);
        int x = digitalRead(ONE_WIRE_PIN);
        delayMicroseconds(50);
        digitalWrite(ONE_WIRE_PIN, HIGH);
        pinMode(ONE_WIRE_PIN, OUTPUT);
        delayMicroseconds(1);
        v = (v >> 1) | (x ? 0x80 : 0);
    }
    *buf = v;
    return true;
}

bool
rxBytes(
    Bus &dev,
    unsigned char *buf,
    int count )
{
    for (int i = 0; i < count; i++)
        rxByte(dev, buf + i);
    return true;
}

unsigned char
crcBytes(
    unsigned char accum,
    unsigned char *buf,
    int count )
{
    unsigned char i;

    while (count > 0) {
        unsigned char b = *buf;

        for (int k = 0; k < 8; k++) {
            i = b ^ accum;
            b >>= 1;
            accum >>= 1;
            if (i & 1)
                accum ^= 0x8c;
        }
        ++buf;
        --count;
    }
    return accum;
}

bool
readROM(
    Bus &bus,
    ROM &rom )
{
    reset(bus);
    txByte(bus, READ_ROM);
    rxBytes(bus, rom.id, sizeof(rom.id));
    return true;
}

bool
matchROM(
    Bus &bus,
    ROM &rom )
{
    reset(bus);
    txByte(bus, MATCH_ROM);
    txBytes(bus, rom.id, sizeof(rom.id));
    return true;
}

bool
skipROM(
    Bus &bus )
{
    reset(bus);
    txByte(bus, SKIP_ROM);
    return true;
}

/**
* reset the bus, send SEARCH ROM command and then do search protocol
* this is broken out because there used to be different hardware drivers
* that did it in different ways.
*/
static void
DoSearch(
    Bus &bus,
    unsigned char *pttn /* [8] */,   // pattern to direct search
    unsigned char *idfnd /* [8] */,  // returns ROM id found
    int &nrmzt )
{
    int bitno;
    unsigned char b0, b1, b2;
    int rmzt = 255;

    reset(bus, (int *)0);
    txByte(bus, SEARCH_ROM);
    for (bitno = 0; bitno < 64; bitno++) {
        rxBit(bus, &b0);
        rxBit(bus, &b1);
        if (!b0 && !b1) {
            b2 = (pttn[bitno / 8] >> (bitno & 7)) & 1;
            if (!b2)
                rmzt = bitno;
        } else {
            b2 = b0;
        }
        txBit(bus, b2);
        idfnd[bitno / 8] &= ~(1 << (bitno & 7));
        idfnd[bitno / 8] |= b2 << (bitno & 7);
    }
    nrmzt = rmzt;
}

bool
searchROM(
    Bus &bus,
    Search &state,
    ROM &rom )
{
again:
    /* if last time yielded no 0-decisions, we're finished */
    if (state.rmzt == 255)
        return false;

    int bitno;
    int i;
    int v;

    /*
    * construct new search pattern:
    * we start with the last-found ROM id, or 0000000000000000.
    * if there was a 0-decision taken, now set that bit, and
    * clear all to the right of it.
    */
    for (bitno = 0; bitno < 64; bitno++) {
        if (bitno < state.rmzt)
            v = (state.last.id[bitno / 8] >> (bitno & 7)) & 1;
        else if (bitno == state.rmzt)
            v = 1;
        else
            v = 0;
        state.last.id[bitno / 8] &= ~(1 << (bitno & 7));
        state.last.id[bitno / 8] |= v << (bitno & 7);
    }
#ifdef DEBUG_ROM_SEARCH
    printf("ptn=");
    for (i = 0; i < 64; i++)
            printf("%d%s", (context->last.id[i / 8] & (1 << (i & 7))) ? 1 : 0,
                            (i & 7) == 7 ? " " : "");
    printf("\nrmzt=%d\n", context->rmzt);
#endif

    DoSearch(bus, state.last.id, state.last.id, state.rmzt);

#ifdef DEBUG_ROM_SEARCH
    printf("fnd=");
    for (i = 0; i < 64; i++)
            printf("%d%s", (context->last.id[i / 8] & (1 << (i & 7))) ? 1 : 0,
                            (i & 7) == 7 ? " " : "");
    printf("\nid=");
    for (i = 0; i < 8; i++)
            printf("%02x ", context->last.id[i]);
    printf(" rmzt=%d\n", context->rmzt);
#endif

    if (state.last.isAllOnes())
        return false;

    if (state.last.isAllZeros()) {
        bus.setError(DOW_E_SHORTED, "One-wire bus shorted");
        return false;
    }

    /* sanity check that id found checksums. if not, go around again. */
    if (crcBytes(0, state.last.id, sizeof(state.last.id)))
        goto again;

    /* copy out id found, if requested */
    rom = state.last;
    return true;
}

bool
ds1820ConvertAndWait(
    Bus &bus,
    ROM *rom )
{
    if (rom != NULL)
        matchROM(bus, *rom);
    else
        skipROM(bus);
    enablePullup(bus);
    txByte(bus, DS1820_CONVERT_TEMPERATURE);
    delay(900);
    disablePullup(bus);
    return true;
}

bool
ds1820ReadTemp(
    Bus &bus,
    ROM *rom,
    float &temp )
{
    unsigned char buf[9];
    int traw, cperc, cremain;

    if (!ds1820ReadScratchpad(bus, rom, buf))
        return false;
    traw = ((buf[1] & 1) ? ~0x7f : 0) | (0x7f & (buf[0] >> 1));
    cremain = buf[6];
    cperc = buf[7];
    if (!cperc) {
        bus.setError(DOW_E_CRC, "Bad read from sensor");
        return false;
    }
    if (buf[0] == 0xaa && buf[1] == 0) {
        bus.setError(DOW_E_DS1820, "Temp poweron value");
        return false;
    }
    temp = traw - 0.25 + (float)(cperc - cremain) / cperc;
    return true;
}

bool
ds1820ReadScratchpad(
    Bus &bus,
    ROM *rom,
    unsigned char *buf )
{
    for (int tries = 0; tries < 3; ++tries) {
        if (rom != NULL)
            matchROM(bus, *rom);
        else
            skipROM(bus);
        txByte(bus, DS1820_READ_SCRATCHPAD);
        rxBytes(bus, buf, 9);
        if (crcBytes(0, buf, 9) == 0)
            return true;
    }
    bus.setError(DOW_E_CRC, "Read scratchpad: Bad CRC");
    return false;
}

}; // namespace DOW

