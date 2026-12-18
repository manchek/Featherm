
#include <Arduino.h>
#include <Wire.h>

#include "SHT40.h"

namespace SHT40 {

#define CRCPOLY 0x31

void
crcByte(
    unsigned char &accum,
    unsigned char b )
{
    unsigned char i;
    char k;

    for (k = 0; k < 8; k++) {
        i = accum ^ b;
        accum <<= 1;
        if (i & 0x80)
            accum ^= CRCPOLY;
        b <<= 1;
    }
}

bool
checkCRC(
    unsigned char buf[6] )
{
    unsigned char accum = 0xff;
    crcByte(accum, buf[0]);
    crcByte(accum, buf[1]);
    crcByte(accum, buf[2]);
    if (accum != 0)
        return false;
    accum = 0xff;
    crcByte(accum, buf[3]);
    crcByte(accum, buf[4]);
    crcByte(accum, buf[5]);
    if (accum != 0)
        return false;
    return true;
}

Sensor::Sensor( unsigned char _addr )
: addr(_addr)
{
    error[0] = 0;
    id[0] = id[1] = id[2] = id[3] = id[4] = id[5] = 0;
};

void
Sensor::getID(
    IDstring& idstr )
{
    for (char i = 0; i < 6; i++)
        sprintf(&idstr[i * 2], "%02x", id[i] & 0xff);
    idstr[12] = 0;
}

void
Sensor::setError(
    const char *msg )
{
    error[0] = 0;
    strncat(error, msg, sizeof(error) - 1);
    error[sizeof(error) - 1] = 0;
}

bool
Sensor::sendRecv(
    byte cmd,
    unsigned char buf[6] )
{
    Wire.beginTransmission(addr);
    Wire.write(cmd);
    Wire.endTransmission();
    delay(10);
    Wire.requestFrom(addr, (byte)6);
    char m = 0;
    while (Wire.available() && m < 6)
        buf[m++] = Wire.read();
    if (m != 6) {
        setError("Failed to read 6 bytes");
        buf[0] = buf[1] = buf[2] = buf[3] = buf[4] = buf[5] = 0;
        return false;
    }
    if (!checkCRC(buf)) {
        setError("Bad CRC");
        buf[0] = buf[1] = buf[2] = buf[3] = buf[4] = buf[5] = 0;
        return false;
    }
    return true;
}

bool
Sensor::initialize()
{
    return sendRecv((byte)0x89, id);
}

bool
Sensor::initialize( unsigned char _addr )
{
    addr = _addr;
    error[0] = 0;
    id[0] = id[1] = id[2] = id[3] = id[4] = id[5] = 0;
    return initialize();
}

bool
Sensor::readSensor(
    float &temp,
    float &rh )
{
    unsigned char rxbuf[6];

    Wire.beginTransmission(addr);
    Wire.write((byte)0x94);   // soft reset
    Wire.endTransmission();
    delay(10);

    if (!sendRecv((byte)0xFD, rxbuf))
        return false;

    int tt = rxbuf[0] * 256 + rxbuf[1];
    int rht = rxbuf[3] * 256 + rxbuf[4];
    temp = (175 * tt) / 65535. - 45;
    rh = (125 * rht) / 65535. - 6;
    return true;
}

};

