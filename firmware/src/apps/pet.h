// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Owly as a companion: its mood follows what is really happening, and it grows as your
// agents finish work.
#pragma once

enum class PetEvent { TaskDone, Approved, Message };
void petEvent(PetEvent e);
int petLevel();  // grows as agents finish work
