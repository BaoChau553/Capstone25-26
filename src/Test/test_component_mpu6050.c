/*
 * test_component_mpu6050.c
 *
 *  Created on: May 7, 2026
 *      Author: ADMIN
 */


/**
 * @file    test_component_mpu6050.c
 * @brief   Hardware test cho CDD_MPU6050 — ket qua in qua UART
 *
 * Goi Test_MPU6050_Run() trong main() sau khi da Init UART va I2C.
 * Mo Serial Monitor 115200 baud de xem ket qua.
 */

#include "test_component_mpu6050.h"
#include "CDD_Uart.h"

/*==============================================================================
 *  PRIVATE: UART print utils
 *============================================================================*/
#define UART_CH (0U)

static void Test_Print(const char *str)
{
    uint16 len = 0U;
    while (str[len] != '\0') { len++; }
    Uart_AsyncSend(UART_CH, (const uint8 *)str, len);
    volatile uint32 d = 10000U;
    while (d-- > 0U) {}
}

static void Test_PrintInt(sint32 val)
{
    char  buf[12];
    uint8 idx = 0U;
    uint8 start;
    uint8 i;
    char  tmp;

    if (val < 0) { buf[idx++] = '-'; val = -val; }
    start = idx;

    if (val == 0)
    {
        buf[idx++] = '0';
    }
    else
    {
        while (val > 0)
        {
            buf[idx++] = (char)('0' + (val % 10));
            val /= 10;
        }
        for (i = 0U; i < (uint8)((idx - start) / 2U); i++)
        {
            tmp = buf[start + i];
            buf[start + i]    = buf[idx - 1U - i];
            buf[idx - 1U - i] = tmp;
        }
    }
    buf[idx] = '\0';
    Test_Print(buf);
}

static void Test_PrintVal(const char *label, sint32 val, const char *unit)
{
    Test_Print("  "); Test_Print(label);
    Test_Print(": "); Test_PrintInt(val);
    Test_Print(" ");  Test_Print(unit);
    Test_Print("\r\n");
}

/*==============================================================================
 *  TC-01: Init
 *============================================================================*/
static void TC01_Init(void)
{
    MPU6050_Status_t st;

    Test_Print("\r\n[TC-01] Init\r\n");
    st = CDD_MPU6050_Init();

    if      (st == MPU6050_OK)          { Test_Print("  [PASS] Init OK\r\n"); }
    else if (st == MPU6050_ID_MISMATCH) { Test_Print("  [FAIL] WHO_AM_I sai - kiem tra AD0=GND\r\n"); }
    else                                { Test_Print("  [FAIL] I2C error - kiem tra day SDA/SCL\r\n"); }
}

/*==============================================================================
 *  TC-02: Doc 1 lan, in tat ca gia tri
 *============================================================================*/
static void TC02_SingleRead(void)
{
    MPU6050_Status_t st;
    MPU6050_Data_t   d;

    Test_Print("\r\n[TC-02] Single Read\r\n");
    st = CDD_MPU6050_Read(&d);

    if (st != MPU6050_OK) { Test_Print("  [FAIL] Read error\r\n"); return; }

    Test_Print("  [PASS] Read OK\r\n");
    Test_Print("  -- Accel raw (LSB) --\r\n");
    Test_PrintVal("ax_raw", (sint32)d.ax_raw, "LSB");
    Test_PrintVal("ay_raw", (sint32)d.ay_raw, "LSB");
    Test_PrintVal("az_raw", (sint32)d.az_raw, "LSB");
    Test_Print("  -- Accel scaled (mg) --\r\n");
    Test_PrintVal("ax_mg ", (sint32)d.ax_mg,  "mg");
    Test_PrintVal("ay_mg ", (sint32)d.ay_mg,  "mg");
    Test_PrintVal("az_mg ", (sint32)d.az_mg,  "mg");
    Test_Print("  -- Gyro raw (LSB) --\r\n");
    Test_PrintVal("gx_raw", (sint32)d.gx_raw, "LSB");
    Test_PrintVal("gy_raw", (sint32)d.gy_raw, "LSB");
    Test_PrintVal("gz_raw", (sint32)d.gz_raw, "LSB");
    Test_Print("  -- Gyro scaled (deg/s) --\r\n");
    Test_PrintVal("gx_dps", (sint32)d.gx_dps, "dps");
    Test_PrintVal("gy_dps", (sint32)d.gy_dps, "dps");
    Test_PrintVal("gz_dps", (sint32)d.gz_dps, "dps");
    Test_Print("  -- Detection --\r\n");
    Test_Print(d.impactDetected   ? "  Impact  : YES\r\n" : "  Impact  : no\r\n");
    Test_Print(d.rolloverDetected ? "  Rollover: YES\r\n" : "  Rollover: no\r\n");
}

/*==============================================================================
 *  TC-03: Sanity — board nam ngang yen tinh
 *    az_mg ~ 1000 (+-200), gyro ~ 0 (<5 dps)
 *============================================================================*/
static void TC03_Sanity(void)
{
    MPU6050_Data_t d;
    MPU6050_Status_t st;
    sint16 diff, az_abs, gx_abs, gy_abs, gz_abs;
    uint8 pass = 0U;

    Test_Print("\r\n[TC-03] Sanity (board nam ngang, yen tinh)\r\n");
    st = CDD_MPU6050_Read(&d);
    if (st != MPU6050_OK) { Test_Print("  [FAIL] Read error\r\n"); return; }

    /* az ~ 1000 mg */
    az_abs = (d.az_mg < 0) ? (sint16)(-d.az_mg) : d.az_mg;
    diff   = az_abs - (sint16)1000;
    if (diff < 0) { diff = (sint16)(-diff); }
    if (diff < 200) { Test_Print("  [PASS] az_mg in [800..1200]\r\n"); pass++; }
    else            { Test_Print("  [FAIL] az_mg out of range\r\n");
                      Test_PrintVal("  az_mg", (sint32)d.az_mg, "mg"); }

    /* gyro ~ 0 */
    gx_abs = (d.gx_dps < 0) ? (sint16)(-d.gx_dps) : d.gx_dps;
    gy_abs = (d.gy_dps < 0) ? (sint16)(-d.gy_dps) : d.gy_dps;
    gz_abs = (d.gz_dps < 0) ? (sint16)(-d.gz_dps) : d.gz_dps;
    if ((gx_abs < 5) && (gy_abs < 5) && (gz_abs < 5))
    {
        Test_Print("  [PASS] Gyro near-zero\r\n"); pass++;
    }
    else
    {
        Test_Print("  [WARN] Gyro not near-zero - giu board yen roi Init lai\r\n");
        Test_PrintVal("  gx", (sint32)d.gx_dps, "dps");
        Test_PrintVal("  gy", (sint32)d.gy_dps, "dps");
        Test_PrintVal("  gz", (sint32)d.gz_dps, "dps");
    }

    Test_Print("  Score: "); Test_PrintInt((sint32)pass); Test_Print("/2\r\n");
}

/*==============================================================================
 *  TC-04: Doc lien tuc 5 lan kiem tra on dinh I2C
 *============================================================================*/
static void TC04_Continuous(void)
{
    MPU6050_Data_t   d;
    MPU6050_Status_t st;
    uint8 i;
    uint8 fail = 0U;

    Test_Print("\r\n[TC-04] Continuous (5 samples)\r\n");

    for (i = 0U; i < 5U; i++)
    {
        st = CDD_MPU6050_Read(&d);
        Test_Print("  ["); Test_PrintInt((sint32)(i + 1U)); Test_Print("] ");

        if (st == MPU6050_OK)
        {
            Test_Print("ax=");     Test_PrintInt((sint32)d.ax_mg);
            Test_Print(" ay=");    Test_PrintInt((sint32)d.ay_mg);
            Test_Print(" az=");    Test_PrintInt((sint32)d.az_mg);
            Test_Print("mg | gx="); Test_PrintInt((sint32)d.gx_dps);
            Test_Print(" gy=");    Test_PrintInt((sint32)d.gy_dps);
            Test_Print(" gz=");    Test_PrintInt((sint32)d.gz_dps);
            Test_Print("dps\r\n");
        }
        else
        {
            Test_Print("READ FAIL\r\n"); fail++;
        }

        volatile uint32 dly = 200000U;
        while (dly-- > 0U) {}
    }

    if (fail == 0U) { Test_Print("  [PASS] 5/5 OK\r\n"); }
    else            { Test_Print("  [FAIL] "); Test_PrintInt((sint32)fail); Test_Print(" fail\r\n"); }
}

/*==============================================================================
 *  PUBLIC: Test_MPU6050_Run
 *============================================================================*/
void Test_MPU6050_Run(void)
{
    Test_Print("\r\n========================================\r\n");
    Test_Print("  MPU6050 CDD Unit Test\r\n");
    Test_Print("========================================\r\n");

    TC01_Init();
    TC02_SingleRead();
    TC03_Sanity();
    TC04_Continuous();

    Test_Print("\r\n========================================\r\n");
    Test_Print("  DONE\r\n");
    Test_Print("========================================\r\n");
}
