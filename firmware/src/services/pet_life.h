// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The owl's life: it grows as your agents finish work, and is glad of a pat or a snack. What draws it is apps/pet.cpp.
#pragma once

enum class PetEvent { TaskDone, Approved, Message, Pat, Snack };
void petEvent(PetEvent e);
int petLevel();
float petToNext();   // 0..1, how far to the next level
int petFullness();   // 0..100, falling since the last snack
bool petHappy();     // for a moment after something good
bool petCurious();   // for a moment after a message
