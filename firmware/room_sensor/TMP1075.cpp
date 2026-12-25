/*
 * TMP1075.cpp - Arduino / ESP32 driver for the TI TMP1075 temperature sensor.
 * MIT License
 */
#include "TMP1075.h"
#include <math.h>

// Max one-shot conversion time is 7 ms (datasheet 6.5); add margin.
static constexpr uint32_t ONE_SHOT_WAIT_MS = 10;

TMP1075::TMP1075(uint8_t address, TwoWire &wire) : _wire(wire), _addr(address) {}

bool TMP1075::begin(bool verifyId) {
    if (!isConnected()) {
        return false;
    }
    if (verifyId) {
        uint16_t id = 0;
        if (!readRegister(REG_DIEID, id)) {
            return false;
        }
        if (id != DEVICE_ID) {
            _lastError = ERR_WRONG_DEVICE;
            return false;
        }
    }
    _lastError = OK;
    return true;
}

#if defined(ARDUINO_ARCH_ESP32)
bool TMP1075::begin(int sda, int scl, uint32_t freq, bool verifyId) {
    _wire.begin(sda, scl, freq);
    return begin(verifyId);
}
#endif

bool TMP1075::isConnected() {
    _wire.beginTransmission(_addr);
    bool ok = (_wire.endTransmission() == 0);
    _lastError = ok ? OK : ERR_I2C_WRITE;
    return ok;
}

// ---------------------------------------------------------------------------
// Low-level register access. All registers are 16 bit, MSB first.
// ---------------------------------------------------------------------------
bool TMP1075::readRegister(uint8_t reg, uint16_t &value) {
    _wire.beginTransmission(_addr);
    _wire.write(reg);
    if (_wire.endTransmission(false) != 0) {  // repeated start
        _lastError = ERR_I2C_WRITE;
        return false;
    }
    if (_wire.requestFrom(_addr, (uint8_t)2) != 2) {
        _lastError = ERR_I2C_READ;
        return false;
    }
    uint8_t msb = _wire.read();
    uint8_t lsb = _wire.read();
    value = ((uint16_t)msb << 8) | lsb;
    _lastError = OK;
    return true;
}

bool TMP1075::writeRegister(uint8_t reg, uint16_t value) {
    _wire.beginTransmission(_addr);
    _wire.write(reg);
    _wire.write((uint8_t)(value >> 8));
    _wire.write((uint8_t)(value & 0xFF));
    if (_wire.endTransmission() != 0) {
        _lastError = ERR_I2C_WRITE;
        return false;
    }
    _lastError = OK;
    return true;
}

// ---------------------------------------------------------------------------
// Conversions: 12-bit two's complement, left-justified (bits 15:4), 1/16 °C
// ---------------------------------------------------------------------------
float TMP1075::rawToCelsius(uint16_t reg) {
    int16_t counts = ((int16_t)reg) >> 4;  // arithmetic shift keeps the sign
    return counts * 0.0625f;
}

uint16_t TMP1075::celsiusToRaw(float celsius) {
    if (isnan(celsius)) celsius = 0.0f;
    if (celsius < TEMP_MIN_C) celsius = TEMP_MIN_C;
    if (celsius > TEMP_MAX_C) celsius = TEMP_MAX_C;
    int16_t counts = (int16_t)lroundf(celsius * 16.0f);  // -2048 … 2047
    return (uint16_t)((uint16_t)counts << 4);
}

// ---------------------------------------------------------------------------
// Temperature
// ---------------------------------------------------------------------------
bool TMP1075::readTemperatureRaw(int16_t &raw12) {
    uint16_t reg;
    if (!readRegister(REG_TEMP, reg)) return false;
    raw12 = ((int16_t)reg) >> 4;
    return true;
}

float TMP1075::readTemperatureC() {
    uint16_t reg;
    if (!readRegister(REG_TEMP, reg)) return NAN;
    return rawToCelsius(reg);
}

float TMP1075::readTemperatureF() {
    float c = readTemperatureC();
    return isnan(c) ? NAN : c * 9.0f / 5.0f + 32.0f;
}

// ---------------------------------------------------------------------------
// Configuration register helpers
// ---------------------------------------------------------------------------
bool TMP1075::updateConfigBits(uint16_t mask, uint16_t bits) {
    uint16_t cfg;
    if (!readRegister(REG_CFGR, cfg)) return false;
    // OS always reads back 0 on TMP1075; never re-trigger it by accident.
    cfg &= ~(1u << BIT_OS);
    cfg = (cfg & ~mask) | (bits & mask);
    return writeRegister(REG_CFGR, cfg);
}

bool TMP1075::readConfigField(uint8_t shift, uint16_t mask, uint8_t &out) {
    uint16_t cfg;
    if (!readRegister(REG_CFGR, cfg)) return false;
    out = (uint8_t)((cfg >> shift) & mask);
    return true;
}

bool TMP1075::shutdown(bool enable) {
    return updateConfigBits(1u << BIT_SD, enable ? (1u << BIT_SD) : 0);
}

bool TMP1075::isShutdown() {
    uint8_t v = 0;
    readConfigField(BIT_SD, 0x1, v);
    return v != 0;
}

bool TMP1075::startOneShot() {
    return updateConfigBits(1u << BIT_OS, 1u << BIT_OS);
}

float TMP1075::readOneShotC() {
    uint16_t cfg;
    if (!readRegister(REG_CFGR, cfg)) return NAN;
    cfg &= ~(1u << BIT_OS);
    // One-shot only works from shutdown: enter it first if needed.
    if (!(cfg & (1u << BIT_SD))) {
        cfg |= (1u << BIT_SD);
        if (!writeRegister(REG_CFGR, cfg)) return NAN;
    }
    if (!writeRegister(REG_CFGR, cfg | (1u << BIT_OS))) return NAN;
    delay(ONE_SHOT_WAIT_MS);
    return readTemperatureC();
}

bool TMP1075::setConversionRate(ConversionRate rate) {
    return updateConfigBits(0x3u << BIT_R0, ((uint16_t)rate & 0x3) << BIT_R0);
}

TMP1075::ConversionRate TMP1075::getConversionRate() {
    uint8_t v = 0;
    readConfigField(BIT_R0, 0x3, v);
    return (ConversionRate)v;
}

bool TMP1075::setFaultQueue(FaultQueue faults) {
    return updateConfigBits(0x3u << BIT_F0, ((uint16_t)faults & 0x3) << BIT_F0);
}

TMP1075::FaultQueue TMP1075::getFaultQueue() {
    uint8_t v = 0;
    readConfigField(BIT_F0, 0x3, v);
    return (FaultQueue)v;
}

bool TMP1075::setAlertMode(AlertMode mode) {
    return updateConfigBits(1u << BIT_TM, mode == ALERT_INTERRUPT ? (1u << BIT_TM) : 0);
}

TMP1075::AlertMode TMP1075::getAlertMode() {
    uint8_t v = 0;
    readConfigField(BIT_TM, 0x1, v);
    return (AlertMode)v;
}

bool TMP1075::setAlertPolarity(AlertPolarity polarity) {
    return updateConfigBits(1u << BIT_POL, polarity == ALERT_ACTIVE_HIGH ? (1u << BIT_POL) : 0);
}

TMP1075::AlertPolarity TMP1075::getAlertPolarity() {
    uint8_t v = 0;
    readConfigField(BIT_POL, 0x1, v);
    return (AlertPolarity)v;
}

// ---------------------------------------------------------------------------
// Limits
// ---------------------------------------------------------------------------
bool TMP1075::setLowLimit(float celsius) {
    return writeRegister(REG_LLIM, celsiusToRaw(celsius));
}

bool TMP1075::setHighLimit(float celsius) {
    return writeRegister(REG_HLIM, celsiusToRaw(celsius));
}

bool TMP1075::setLimits(float lowC, float highC) {
    if (lowC > highC) {
        float t = lowC; lowC = highC; highC = t;
    }
    return setLowLimit(lowC) && setHighLimit(highC);
}

float TMP1075::getLowLimit() {
    uint16_t reg;
    if (!readRegister(REG_LLIM, reg)) return NAN;
    return rawToCelsius(reg);
}

float TMP1075::getHighLimit() {
    uint16_t reg;
    if (!readRegister(REG_HLIM, reg)) return NAN;
    return rawToCelsius(reg);
}

bool TMP1075::disableAlert() {
    return setLowLimit(TEMP_MIN_C) && setHighLimit(TEMP_MAX_C);
}

// ---------------------------------------------------------------------------
// Misc
// ---------------------------------------------------------------------------
uint16_t TMP1075::readDeviceId() {
    uint16_t id = 0;
    if (!readRegister(REG_DIEID, id)) return 0;
    return id;
}

bool TMP1075::resetToDefaults() {
    return writeRegister(REG_CFGR, 0x00FF) &&
           writeRegister(REG_LLIM, 0x4B00) &&
           writeRegister(REG_HLIM, 0x5000);
}

bool TMP1075::generalCallReset() {
    _wire.beginTransmission((uint8_t)0x00);
    _wire.write((uint8_t)0x06);
    bool ok = (_wire.endTransmission() == 0);
    _lastError = ok ? OK : ERR_I2C_WRITE;
    return ok;
}
