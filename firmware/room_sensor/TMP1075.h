/*
 * TMP1075.h - Arduino / ESP32 driver for the Texas Instruments TMP1075
 *             digital temperature sensor (I2C / SMBus).
 *
 * Based on TI datasheet SBOS854F (rev. June 2024).
 *
 *  - 12-bit, 0.0625 °C/LSB, two's complement, left-justified registers
 *  - Registers: TEMP (00h), CFGR (01h), LLIM (02h), HLIM (03h), DIEID (0Fh)
 *  - Up to 32 I2C addresses (A0/A1 tied to GND, V+, SDA or SCL; A2 to GND/V+)
 *
 * MIT License
 */
#pragma once

#include <Arduino.h>
#include <Wire.h>

class TMP1075 {
public:
    // ---- Register pointers -------------------------------------------------
    static constexpr uint8_t REG_TEMP  = 0x00;
    static constexpr uint8_t REG_CFGR  = 0x01;
    static constexpr uint8_t REG_LLIM  = 0x02;
    static constexpr uint8_t REG_HLIM  = 0x03;
    static constexpr uint8_t REG_DIEID = 0x0F;  // not present on TMP1075N

    static constexpr uint16_t DEVICE_ID      = 0x7500;
    static constexpr uint8_t  DEFAULT_ADDRESS = 0x48;  // A2=A1=A0=GND

    // Rail values for the limit registers (datasheet 7.4.4)
    static constexpr float TEMP_MIN_C = -128.0f;
    static constexpr float TEMP_MAX_C = 127.9375f;

    // ---- Configuration register fields ---------------------------------------
    // Time between conversions in continuous mode (CFGR bits 14:13)
    enum ConversionRate : uint8_t {
        RATE_27_5MS = 0,  // default
        RATE_55MS   = 1,
        RATE_110MS  = 2,
        RATE_220MS  = 3,
    };

    // Consecutive faults needed to trigger ALERT (CFGR bits 12:11)
    enum FaultQueue : uint8_t {
        FAULTS_1 = 0,  // default
        FAULTS_2 = 1,
        FAULTS_3 = 2,  // 4 faults on TMP1075N
        FAULTS_4 = 3,  // 6 faults on TMP1075N
    };

    // ALERT pin behaviour (CFGR bit 9, TM)
    enum AlertMode : uint8_t {
        ALERT_COMPARATOR = 0,  // default: active while T >= THIGH, until T < TLOW
        ALERT_INTERRUPT  = 1,  // latched until any register read / SMBus ARA / shutdown
    };

    // ALERT pin polarity (CFGR bit 10, POL)
    enum AlertPolarity : uint8_t {
        ALERT_ACTIVE_LOW  = 0,  // default (open-drain, needs pull-up)
        ALERT_ACTIVE_HIGH = 1,
    };

    // Result of the last bus operation
    enum Error : uint8_t {
        OK = 0,
        ERR_I2C_WRITE,      // NACK / bus error while writing
        ERR_I2C_READ,       // wrong number of bytes returned
        ERR_WRONG_DEVICE,   // device ID did not match 0x7500
    };

    /**
     * @param address 7-bit I2C address (0x48 when A0, A1, A2 are tied to GND).
     * @param wire    I2C bus to use (Wire or Wire1 on ESP32).
     */
    explicit TMP1075(uint8_t address = DEFAULT_ADDRESS, TwoWire &wire = Wire);

    /**
     * Start the sensor on a bus you have already initialised with Wire.begin().
     * If the bus has not been started, call the ESP32 overload below instead.
     * @param verifyId Read the device ID register and check it is 0x7500.
     *                 Pass false for the TMP1075N (it has no ID register).
     * @return true if the device answered (and the ID matched).
     */
    bool begin(bool verifyId = true);

#if defined(ARDUINO_ARCH_ESP32)
    /**
     * ESP32 convenience: start the I2C bus on the given pins, then the sensor.
     * @param sda  GPIO used for SDA (dev board default: 21)
     * @param scl  GPIO used for SCL (dev board default: 22)
     * @param freq I2C clock in Hz (100 kHz or 400 kHz)
     */
    bool begin(int sda, int scl, uint32_t freq = 400000, bool verifyId = true);
#endif

    /** True if the device ACKs its address. */
    bool isConnected();

    // ---- Temperature -------------------------------------------------------
    /** Latest conversion in °C. Returns NAN on bus error. */
    float readTemperatureC();
    /** Latest conversion in °F. Returns NAN on bus error. */
    float readTemperatureF();
    /** Latest conversion as a signed 12-bit count (1 LSB = 0.0625 °C). */
    bool readTemperatureRaw(int16_t &raw12);

    // ---- Power / one-shot ----------------------------------------------------
    /** Enter (true) or leave (false) shutdown mode (~0.37 µA typ.). */
    bool shutdown(bool enable = true);
    bool wake() { return shutdown(false); }
    bool isShutdown();

    /**
     * Start a single conversion. Only meaningful while in shutdown mode;
     * the device goes back to shutdown when the conversion is done (~7 ms max).
     */
    bool startOneShot();

    /**
     * Blocking helper: put the device in shutdown if it is not already,
     * trigger a one-shot conversion, wait for it, and return the result in °C.
     * Leaves the device in shutdown. Returns NAN on bus error.
     */
    float readOneShotC();

    // ---- Configuration -------------------------------------------------------
    bool setConversionRate(ConversionRate rate);
    ConversionRate getConversionRate();

    bool setFaultQueue(FaultQueue faults);
    FaultQueue getFaultQueue();

    /** Changing the mode also clears the fault counter and alert history. */
    bool setAlertMode(AlertMode mode);
    AlertMode getAlertMode();

    bool setAlertPolarity(AlertPolarity polarity);
    AlertPolarity getAlertPolarity();

    // ---- Alert limits ----------------------------------------------------------
    /** Values are clamped to -128 … +127.9375 °C and rounded to 0.0625 °C. */
    bool setLowLimit(float celsius);
    bool setHighLimit(float celsius);
    bool setLimits(float lowC, float highC);
    float getLowLimit();   // NAN on bus error
    float getHighLimit();  // NAN on bus error

    /** Disable the ALERT pin by setting both limits to the rail values. */
    bool disableAlert();

    // ---- Misc ------------------------------------------------------------------
    /** Read the DIEID register (0x7500 on TMP1075). Returns 0 on error. */
    uint16_t readDeviceId();

    /**
     * Restore this sensor's power-on register values
     * (CFGR=00FFh, LLIM=4B00h → 75 °C, HLIM=5000h → 80 °C).
     * Only touches this device, unlike a general-call reset.
     */
    bool resetToDefaults();

    /**
     * Issue an I2C general-call reset (address 0x00, command 0x06).
     * WARNING: every device on the bus that supports general call will reset.
     */
    bool generalCallReset();

    // ---- Low-level access --------------------------------------------------------
    bool readRegister(uint8_t reg, uint16_t &value);
    bool writeRegister(uint8_t reg, uint16_t value);
    bool readConfig(uint16_t &cfg) { return readRegister(REG_CFGR, cfg); }
    bool writeConfig(uint16_t cfg) { return writeRegister(REG_CFGR, cfg); }

    uint8_t address() const { return _addr; }
    Error lastError() const { return _lastError; }

    // ---- Conversion helpers (public so they can be unit-tested / reused) -----
    static float rawToCelsius(uint16_t reg);
    static uint16_t celsiusToRaw(float celsius);

private:
    // CFGR bit positions
    static constexpr uint8_t BIT_OS  = 15;
    static constexpr uint8_t BIT_R0  = 13;  // R1:R0 = bits 14:13
    static constexpr uint8_t BIT_F0  = 11;  // F1:F0 = bits 12:11
    static constexpr uint8_t BIT_POL = 10;
    static constexpr uint8_t BIT_TM  = 9;
    static constexpr uint8_t BIT_SD  = 8;

    bool updateConfigBits(uint16_t mask, uint16_t bits);
    bool readConfigField(uint8_t shift, uint16_t mask, uint8_t &out);

    TwoWire &_wire;
    uint8_t  _addr;
    Error    _lastError = OK;
};
