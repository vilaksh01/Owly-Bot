// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The control panel pulled down from the top right: the switches you reach for all day.
#pragma once

void quickOpen();
void quickClose();
bool quickShowing();  // the panel or the torch
void quickPoll();     // call from loop(), while the screen is on
