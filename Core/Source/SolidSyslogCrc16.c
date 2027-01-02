/* SPDX-FileCopyrightText: Copyright 2026 Cozens Software Solutions Limited
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-PolyForm-Internal-Use-1.0.0 OR LicenseRef-COSOSO-Commercial
 */

/*
 * CRC-16/CCITT-FALSE (ITU-T V.41)
 *   Polynomial: 0x1021  Init: 0xFFFF  RefIn: false  RefOut: false  XorOut: 0x0000
 *
 * Check value 0x29B1 from Greg Cook's CRC catalogue
 *   (reveng.sourceforge.io/crc-catalogue/16.htm, entry crc-16-ibm-3740).
 */

#include "SolidSyslogCrc16.h"

uint16_t SolidSyslogCrc16_Compute(const uint8_t* data, uint16_t length)
{
    const uint16_t initialValue = 0xFFFFU;
    const uint16_t polynomial = 0x1021U;
    const uint16_t mostSignificantBit = 0x8000U;
    uint16_t crc = initialValue;

    for (uint16_t i = 0U; i < length; i++)
    {
        crc ^= (uint16_t) ((uint16_t) data[i] << 8U);

        for (uint_fast8_t bit = 0U; bit < 8U; bit++)
        {
            if ((crc & mostSignificantBit) != 0U)
            {
                crc = (uint16_t) ((crc << 1) ^ polynomial);
            }
            else
            {
                crc = (uint16_t) (crc << 1);
            }
        }
    }

    return crc;
}
