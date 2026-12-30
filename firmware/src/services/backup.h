// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Your settings on the card, and back. What is in a backup: core/data/backup.h.
#pragma once
#include <time.h>

bool backupSave();
bool backupThere();    // is there one on the card?
time_t backupMade();   // when, by the card; 0 if there is none
// Puts the settings back into storage. Restart right after it: what is in memory is still the old, and would be saved again.
// False if the file is not whole, and then nothing has changed, or if the storage is full.
bool backupRestore();
