// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "hal/card.h"

#include <M5Unified.h>
#include <SD.h>
#include <SPI.h>

bool cardMount(int mhz) {  // never formats
  static bool wired = false;
  int select = M5.getPin(m5::pin_name_t::sd_spi_cs);
  if (wired) {
    SD.end();
  } else {
    SPI.begin(M5.getPin(m5::pin_name_t::sd_spi_sclk), M5.getPin(m5::pin_name_t::sd_spi_cipo),
              M5.getPin(m5::pin_name_t::sd_spi_copi), select);
    wired = true;
  }
  return SD.begin(select, SPI, mhz * 1000000);
}
int cardType() { return SD.cardType(); }

const Drive CARD = {SD, [] { return cardMount(20); }, [] { return SD.cardSize(); }, [] { return SD.totalBytes(); },
                    [] { return SD.usedBytes(); }};
